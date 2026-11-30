//===--- Implementation of a platform independent file data structure -----===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "file.h"

#include "hdr/errno_macros.h"
#include "hdr/func/realloc.h"
#include "hdr/stdio_macros.h"
#include "hdr/types/off_t.h"
#include "hdr/wchar_macros.h"
#include "src/__support/CPP/new.h"
#include "src/__support/CPP/scope.h"
#include "src/__support/CPP/span.h"
#include "src/__support/alloc-checker.h"
#include "src/__support/error_or.h"
#include "src/__support/libc_errno.h"
#include "src/__support/macros/config.h"
#include "src/__support/wchar/restartable_converter.h"
#include "src/string/memory_utils/inline_memcpy.h"
#ifdef LIBC_FULL_BUILD
#include "src/locale/locale_storage.h"
#endif

namespace LIBC_NAMESPACE_DECL {
File *File::list_all = nullptr;
cpp::Atomic<File *> File::standard_streams[3]{};
Mutex File::list_lock(/*timed=*/false, /*recursive=*/false, /*robust=*/false,
                      /*pshared=*/false);

File::Orientation File::try_set_orientation_unlocked(Orientation requested) {
  if (orientation != Orientation::UNORIENTED ||
      requested == Orientation::UNORIENTED)
    return orientation;
  if (requested == Orientation::WIDE && !platform_wide_write) {
#ifdef LIBC_FULL_BUILD
    auto *category =
        internal::locale_snapshot(internal::thread_locale).__data[LC_CTYPE];
    if (!internal::retain_locale_category(category)) {
      libc_errno = ENOMEM;
      return orientation;
    }
    wide_category = category;
    wide_utf8 = category->utf8;
#else
    wide_utf8 = internal::locale_is_utf8();
#endif
  }
  orientation = requested;
  return orientation;
}

void File::release_encoding_unlocked() {
#ifdef LIBC_FULL_BUILD
  if (wide_category)
    internal::release_locale_category(wide_category);
#endif
  wide_category = nullptr;
}

// Adds a file to the global list of all open files.
void File::add_file(File *f) {
  File::list_lock.lock();
  f->next = File::list_all;
  f->prev = nullptr;
  if (File::list_all != nullptr)
    File::list_all->prev = f;
  File::list_all = f;
  File::list_lock.unlock();
}

// Removes a file from the global list of all open files.
void File::remove_file(File *f) {
  File::list_lock.lock();
  if (f->prev != nullptr)
    f->prev->next = f->next;
  if (f->next != nullptr)
    f->next->prev = f->prev;
  if (File::list_all == f)
    File::list_all = f->next;
  f->prev = nullptr;
  f->next = nullptr;
  File::list_lock.unlock();
}

File *File::get_first_file() { return File::list_all; }
void File::lock_list() { File::list_lock.lock(); }
void File::unlock_list() { File::list_lock.unlock(); }

bool File::release_backend_unlocked() {
  if (!destroy_object)
    return false;
  flush_unlocked();
  platform_close(get_backend());
  backend = nullptr;
  // A failed replacement still needs to destroy the original object, without
  // closing or publishing the old association a second time.
  platform_close = [](File *) { return 0; };
  platform_flush = nullptr;
  platform_wide_write = nullptr;
  has_descriptor = false;
  reset_stream_state_unlocked(0);
  return true;
}

void File::install_backend_unlocked(File *replacement) {
  backend = replacement;
  platform_write = replacement->platform_write;
  platform_read = replacement->platform_read;
  platform_seek = replacement->platform_seek;
  platform_close = replacement->platform_close;
  platform_buffer_mode = replacement->platform_buffer_mode;
  platform_flush = replacement->platform_flush;
  platform_wide_write = replacement->platform_wide_write;
  has_descriptor = replacement->has_descriptor;
  reset_stream_state_unlocked(replacement->mode);
}

// Positive short writes make progress, not an error. Keep the committed count
// on failure, and never retry a backend error (including EINTR).
static FileIOResult write_all(File::WriteFunc *write, File *backend,
                              const void *data, size_t len,
                              size_t *progress = nullptr) {
  const auto *bytes = static_cast<const uint8_t *>(data);
  size_t written = 0;
  while (written < len) {
    auto result = write(backend, bytes + written, len - written);
    written += result.value;
    if (progress)
      *progress = written;
    if (result.has_error())
      return {written, result.error};
    if (!result.value)
      return {written, EIO};
  }
  return written;
}

FileIOResult File::write_unlocked(const void *data, size_t len) {
  switch (orientation) {
  case Orientation::WIDE:
    err = true;
    return {0, EINVAL};
  case Orientation::UNORIENTED:
    orientation = Orientation::BYTE;
    break;
  case Orientation::BYTE:
    break;
  }
  return write_unlocked_impl(data, len);
}

FileIOResult File::write_diagnostic_unlocked(const char *data, size_t len) {
  if (!len)
    return size_t(0);
  if (orientation != Orientation::WIDE) {
    auto result = write_unlocked_impl(data, len);
    if (result.value != len && !result.has_error()) {
      err = true;
      result.error = EIO;
    }
    return result;
  }

  initialize_buffer_mode_unlocked();
  if (bufmode == _IONBF && !platform_wide_write)
    return write_diagnostic_nbf(data, len);

  internal::mbstate state;
  auto converter = internal::RestartableConverter::current();
  size_t consumed = 0;
  for (size_t i = 0; i < len; ++i) {
    uint8_t byte = uint8_t(data[i]);
    uint32_t scalar;
    auto decoded = converter.decode(&scalar, {&byte, 1}, state);
    if (!decoded) {
      err = true;
      return {consumed, decoded.error()};
    }
    if (*decoded == size_t(-2))
      continue;
    wchar_t wc = static_cast<wchar_t>(scalar);
    auto result = write_wide_unlocked(&wc, 1, true);
    if (result.value == 1)
      consumed = i + 1;
    if (result.has_error())
      return {consumed, result.error};
    if (result.value != 1) {
      err = true;
      return {consumed, EIO};
    }
  }
  if (!converter.boundary(state)) {
    err = true;
    return {consumed, EILSEQ};
  }
  return len;
}

FileIOResult File::write_diagnostic_nbf(const char *data, size_t len) {
  internal::mbstate input_state;
  auto converter = internal::RestartableConverter::current();
  size_t cursor = 0, consumed = 0;
  // Preserve a custom flush callback's existing per-character cadence.
  const size_t character_limit = platform_flush ? 1 : 64;
  while (cursor < len) {
    uint8_t bytes[256];
    struct Boundary {
      size_t input_end, output_end;
      internal::mbstate state;
    } boundaries[64];
    size_t length = 0, characters = 0;
    int encoding_error = 0;
    auto output_state = mbstate;
    while (cursor < len && characters < character_limit &&
           length <= sizeof(bytes) - internal::MAX_LOCALE_CHARACTER_BYTES) {
      uint8_t byte = uint8_t(data[cursor++]);
      uint32_t scalar;
      auto decoded = converter.decode(&scalar, {&byte, 1}, input_state);
      if (!decoded) {
        encoding_error = decoded.error();
        break;
      }
      if (*decoded == size_t(-2))
        continue;
      if (!write_allowed()) {
        err = true;
        return {consumed, EBADF};
      }
      auto encoded = encode_wide(static_cast<wchar_t>(scalar), bytes + length,
                                 output_state);
      if (!encoded) {
        encoding_error = encoded.error();
        break;
      }
      length += *encoded;
      boundaries[characters++] = {cursor, length, output_state};
    }

    // Emit the valid prefix before reporting a later encoding error. No
    // unwritten bytes survive this call, and completed characters remain
    // committed even if a subsequent backend call unwinds.
    if (characters) {
      begin_output();
      if (pos || wide_size) {
        int error = flush_unlocked();
        if (error)
          return {consumed, error};
      }
      size_t written = 0;
      FileIOResult result(0);
      {
        cpp::scope_exit commit([&] {
          for (size_t i = 0; i < characters; ++i) {
            if (boundaries[i].output_end > written)
              break;
            mbstate = wide_output_state = boundaries[i].state;
            consumed = boundaries[i].input_end;
          }
        });
        result = write_all(platform_write, get_backend(), bytes, length,
                           &written);
      }
      if (result.has_error()) {
        err = true;
        return {consumed, result.error};
      }
      if (platform_flush) {
        int error = flush_unlocked();
        if (error)
          return {consumed, error};
      }
    }
    if (encoding_error) {
      err = true;
      return {consumed, encoding_error};
    }
  }
  if (!converter.boundary(input_state)) {
    err = true;
    return {consumed, EILSEQ};
  }
  return len;
}

FileIOResult File::write_unlocked_impl(const void *data, size_t len) {
  if (!write_allowed()) {
    err = true;
    return {0, EBADF};
  }

  initialize_buffer_mode_unlocked();
  begin_output();

  if (bufmode == _IONBF) { // unbuffered.
    FileIOResult ret_val =
        write_unlocked_nbf(static_cast<const uint8_t *>(data), len);
    if (!ret_val.has_error())
      ret_val.error = flush_unlocked();
    return ret_val;
  }
  // The fallback array guarantees input pushback; it is not an output buffer.
  if (buf == ungetc_buf)
    return write_unlocked_nbf(static_cast<const uint8_t *>(data), len);
  if (bufmode == _IOFBF) // fully buffered
    return write_unlocked_fbf(static_cast<const uint8_t *>(data), len);
  return write_unlocked_lbf(static_cast<const uint8_t *>(data),
                            len); // line buffered
}

FileIOResult File::write_unlocked_nbf(const uint8_t *data, size_t len) {
  if (pos > 0) { // If the buffer is not empty
    int error = flush_unlocked();
    if (error) {
      // No bytes from data were written, so return 0.
      return {0, error};
    }
  }

  FileIOResult write_result =
      write_all(platform_write, get_backend(), data, len);
  if (write_result.has_error() || write_result < len)
    err = true;
  return write_result;
}

FileIOResult File::write_unlocked_fbf(const uint8_t *data, size_t len) {
  const size_t init_pos = pos;
  const size_t bufspace = bufsize - pos;

  if (len == 1 && bufspace != 0) {
    buf[pos++] = *data;
    return 1;
  }

  // If data is too large to be buffered at all, then just write it unbuffered.
  if (len > bufspace + bufsize)
    return write_unlocked_nbf(data, len);

  // we split |data| (conceptually) using the split point. Then we handle the
  // two pieces separately.
  const size_t split_point = len < bufspace ? len : bufspace;

  // The primary piece is the piece of |data| we want to write to the buffer
  // before flushing. It will always fit into the buffer, since the split point
  // is defined as being min(len, bufspace), and it will always exist if len is
  // non-zero.
  cpp::span<const uint8_t> primary(data, split_point);

  // The second piece is the remainder of |data|. It is written to the buffer if
  // it fits, or written directly to the output if it doesn't. If the primary
  // piece fits entirely in the buffer, the remainder may be nothing.
  cpp::span<const uint8_t> remainder(
      static_cast<const uint8_t *>(data) + split_point, len - split_point);

  cpp::span<uint8_t> bufref(static_cast<uint8_t *>(buf), bufsize);

  // Copy the first piece into the buffer.
  inline_memcpy(bufref.data() + pos, primary.data(), primary.size());
  pos += primary.size();

  // If there is no remainder, we can return early, since the first piece has
  // fit completely into the buffer.
  if (remainder.size() == 0)
    return len;

  // We need to flush the buffer now, since there is still data and the buffer
  // is full.
  const size_t write_size = pos;

  FileIOResult buf_result(0);
  size_t bytes_written = 0;
  {
    // Also commit completed writes if a later backend call unwinds. Retain
    // only previously accepted bytes, not uncommitted data from this request.
    cpp::scope_exit commit([&] {
      pos = bytes_written < init_pos ? init_pos - bytes_written : 0;
      for (size_t i = 0; i < pos; ++i)
        buf[i] = buf[i + bytes_written];
    });
    buf_result = write_all(platform_write, get_backend(), buf, write_size,
                           &bytes_written);
  }

  // If less bytes were written than expected, then an error occurred. Return
  // the number of bytes that have been written from |data|.
  if (buf_result.has_error() || bytes_written < write_size) {
    err = true;
    return {bytes_written <= init_pos ? 0 : bytes_written - init_pos,
            buf_result.error ? buf_result.error : EIO};
  }
  pos = 0;

  // The second piece is handled basically the same as the first, although we
  // know that if the second piece has data in it then the buffer has been
  // flushed, meaning that pos is always 0.
  if (remainder.size() < bufsize) {
    inline_memcpy(bufref.data(), remainder.data(), remainder.size());
    pos = remainder.size();
  } else {

    FileIOResult result = write_all(platform_write, get_backend(),
                                    remainder.data(), remainder.size());
    bytes_written = result.value;

    // If less bytes were written than expected, then an error occurred. Return
    // the number of bytes that have been written from |data|.
    if (result.has_error() || bytes_written < remainder.size()) {
      err = true;
      return {primary.size() + bytes_written, result.error};
    }
  }

  return len;
}

FileIOResult File::write_unlocked_lbf(const uint8_t *data, size_t len) {
  constexpr uint8_t NEWLINE_CHAR = '\n';
  size_t last_newline = len;
  for (size_t i = len; i >= 1; --i) {
    if (data[i - 1] == NEWLINE_CHAR) {
      last_newline = i - 1;
      break;
    }
  }

  // If there is no newline, treat this as fully buffered.
  if (last_newline == len) {
    return write_unlocked_fbf(data, len);
  }

  // we split |data| (conceptually) using the split point. Then we handle the
  // two pieces separately.
  const size_t split_point = last_newline + 1;

  // The primary piece is everything in |data| up to the newline. It's written
  // unbuffered to the output.
  cpp::span<const uint8_t> primary(data, split_point);

  // The second piece is the remainder of |data|. It is written fully buffered,
  // meaning it may stay in the buffer if it fits.
  cpp::span<const uint8_t> remainder(
      static_cast<const uint8_t *>(data) + split_point, len - split_point);

  FileIOResult first = write_unlocked_nbf(primary.data(), primary.size());
  if (first.has_error() || first.value < primary.size()) {
    err = true;
    return first;
  }

  int flush_error = flush_unlocked();
  if (flush_error)
    return {first.value, flush_error};

  FileIOResult second = write_unlocked_fbf(remainder.data(), remainder.size());
  return {first.value + second.value, second.error};
}

FileIOResult File::read_unlocked(void *data, size_t len) {
  switch (orientation) {
  case Orientation::WIDE:
    err = true;
    return {0, EINVAL};
  case Orientation::UNORIENTED:
    orientation = Orientation::BYTE;
    break;
  case Orientation::BYTE:
    break;
  }
  return read_unlocked_impl(data, len);
}

FileIOResult File::read_unlocked_impl(void *data, size_t len) {
  if (!read_allowed()) {
    err = true;
    return {0, EBADF};
  }

  initialize_buffer_mode_unlocked();
  prev_op = FileOp::READ;

  if (bufmode == _IONBF) { // unbuffered.
    if (len)
      flush_line_buffered_before_read();
    return read_unlocked_nbf(static_cast<uint8_t *>(data), len);
  }
  if (len == 1 && byte_pushback == EOF && pos < read_limit) {
    *static_cast<uint8_t *>(data) = buf[pos++];
    return 1;
  }
  // Both line-buffered and fully buffered input use the same read buffer.
  return read_unlocked_fbf(static_cast<uint8_t *>(data), len);
}

void File::flush_line_buffered_before_read() {
  auto flush = [this](File *file) {
    if (!file || file == this || !file->try_lock())
      return;
    cpp::scope_exit unlock([file] { file->unlock(); });
    if (file->line_buffered() && file->writing())
      (void)file->flush_unlocked();
  };
  for (auto &slot : standard_streams)
    flush(slot.load(cpp::MemoryOrder::ACQUIRE));
  // Input already holds its stream lock. POSIX permits skipping busy output
  // when deadlock cannot be excluded; do not block on the registry either.
  if (list_lock.try_lock() != MutexError::NONE)
    return;
  cpp::scope_exit unlock([] { list_lock.unlock(); });
  for (File *file = list_all; file; file = file->next)
    flush(file);
}

size_t File::copy_data_from_buf(uint8_t *data, size_t len) {
  if (len == 0)
    return 0;
  size_t prefix = 0;
  if (byte_pushback != EOF) {
    *data++ = static_cast<uint8_t>(byte_pushback);
    byte_pushback = EOF;
    --len;
    prefix = 1;
  }
  cpp::span<uint8_t> bufref(static_cast<uint8_t *>(buf), bufsize);
  cpp::span<uint8_t> dataref(static_cast<uint8_t *>(data), len);

  // Because read_limit is always greater than equal to pos,
  // available_data is never a wrapped around value.
  size_t available_data = read_limit - pos;
  if (len <= available_data) {
    inline_memcpy(dataref.data(), bufref.data() + pos, len);
    pos += len;
    return prefix + len;
  }

  // Copy all of the available data.
  inline_memcpy(dataref.data(), bufref.data() + pos, available_data);
  read_limit = pos = 0; // Reset the pointers.

  return prefix + available_data;
}

FileIOResult File::read_unlocked_fbf(uint8_t *data, size_t len) {
  size_t total = copy_data_from_buf(data, len);
  while (total < len && !eof) {
    if (bufmode == _IOLBF)
      flush_line_buffered_before_read();
    size_t remaining = len - total;
    bool direct = remaining > bufsize;
    auto result = platform_read(get_backend(), direct ? data + total : buf,
                                direct ? remaining : bufsize);
    if (direct) {
      total += result.value;
    } else {
      pos = 0;
      read_limit = result.value;
      total += copy_data_from_buf(data + total, remaining);
    }
    if (result.has_error()) {
      err = true;
      return {total, result.error};
    }
    // A positive short read is progress, not an EOF observation (for example
    // when a pipe writer supplies a record in multiple writes).
    if (result.value == 0)
      eof = true;
  }
  return total;
}

FileIOResult File::read_unlocked_nbf(uint8_t *data, size_t len) {
  size_t total = copy_data_from_buf(data, len);
  while (total < len && !eof) {
    auto result = platform_read(get_backend(), data + total, len - total);
    total += result.value;
    if (result.has_error()) {
      err = true;
      return {total, result.error};
    }
    if (result.value == 0)
      eof = true;
  }
  return total;
}

int File::ungetc_unlocked(int c) {
  // There is no meaning to unget if:
  // 1. You are trying to push back EOF.
  // 2. Read operations are not allowed on this file.
  // 3. Pending output has not been synchronized.
  if (c == EOF || !read_allowed() ||
      (prev_op == FileOp::WRITE && (pos || wide_size)) || byte_pushback != EOF)
    return EOF;

  switch (orientation) {
  case Orientation::WIDE:
    err = true;
    return EOF;
  case Orientation::UNORIENTED:
    orientation = Orientation::BYTE;
    break;
  case Orientation::BYTE:
    break;
  }

  cpp::span<uint8_t> bufref(static_cast<uint8_t *>(buf), bufsize);
  if (read_limit == 0) {
    // If |read_limit| is zero, it can mean three things:
    //   a. This file was just created.
    //   b. The previous operation was a seek operation.
    //   c. The previous operation was a read operation which emptied
    //      the buffer.
    // For all the above cases, we simply write |c| at the beginning
    // of the buffer and bump |read_limit|. Note that |pos| will also
    // be zero in this case, so we don't need to adjust it.
    bufref[0] = static_cast<unsigned char>(c);
    ++read_limit;
  } else {
    // If |read_limit| is non-zero, it means that there is data in the buffer
    // from a previous read operation. Which would also mean that |pos| is not
    // zero. So, we decrement |pos| and write |c| in to the buffer at the new
    // |pos|. Scanner lookahead can restore the buffer to its beginning;
    // leave a separate slot for the caller's guaranteed pushback byte.
    if (pos == 0) {
      byte_pushback = static_cast<unsigned char>(c);
    } else {
      --pos;
      bufref[pos] = static_cast<unsigned char>(c);
    }
  }

  eof = false; // There is atleast one character that can be read now.
  prev_op = FileOp::READ;
  return static_cast<unsigned char>(c);
}

ErrorOr<int> File::seek(off_t offset, int whence) {
  FileLock lock(this);
  return seek_unlocked(offset, whence);
}

ErrorOr<int> File::seek_unlocked(off_t offset, int whence) {
  if (prev_op == FileOp::WRITE && (pos || wide_size)) {
    int error = flush_unlocked();
    if (error)
      return Error(error);
  } else if (prev_op == FileOp::READ && whence == SEEK_CUR) {
    // More data could have been read out from the platform file than was
    // required. So, we have to adjust the offset we pass to platform seek
    // function. Note that read_limit >= pos is always true.
    if (__builtin_sub_overflow(offset, read_limit - pos, &offset) ||
        __builtin_sub_overflow(offset, wide_pushback_bytes, &offset) ||
        __builtin_sub_overflow(offset, wide_lookahead_bytes, &offset) ||
        __builtin_sub_overflow(offset, byte_pushback != EOF, &offset))
      return Error(EOVERFLOW);
  }
  auto result = platform_seek(get_backend(), offset, whence);
  if (!result.has_value())
    return Error(result.error());

  pos = read_limit = 0;
  wide_pushback_bytes = 0;
  wide_lookahead_bytes = 0;
  wide_input_bytes = 0;
  byte_pushback = EOF;
  prev_op = FileOp::SEEK;
  // Reset the eof flag as a seek might move the file position to some place
  // readable.
  eof = false;
  if (orientation == Orientation::WIDE ||
      orientation == Orientation::UNORIENTED)
    mbstate = wide_output_state = internal::mbstate();

  return 0;
}

ErrorOr<off_t> File::tell() {
  FileLock lock(this);
  return tell_unlocked();
}

ErrorOr<off_t> File::tell_unlocked() {
  auto seek_target = prev_op == FileOp::WRITE && (pos || wide_size) &&
                             (mode & ModeFlags(OpenMode::APPEND))
                         ? SEEK_END
                         : SEEK_CUR;
  auto result = platform_seek(get_backend(), 0, seek_target);
  if (!result.has_value())
    return Error(result.error());
  off_t platform_offset = result.value();
  if (prev_op == FileOp::READ) {
    if (__builtin_sub_overflow(platform_offset, read_limit - pos,
                               &platform_offset) ||
        __builtin_sub_overflow(platform_offset, wide_pushback_bytes,
                               &platform_offset) ||
        __builtin_sub_overflow(platform_offset, wide_lookahead_bytes,
                               &platform_offset) ||
        __builtin_sub_overflow(platform_offset, byte_pushback != EOF,
                               &platform_offset))
      return Error(EOVERFLOW);
  } else if (prev_op == FileOp::WRITE) {
    auto pending = pending_wide_bytes();
    if (!pending)
      return Error(pending.error());
    if (__builtin_add_overflow(platform_offset, pos, &platform_offset) ||
        __builtin_add_overflow(platform_offset, *pending, &platform_offset))
      return Error(EOVERFLOW);
  }
  return platform_offset;
}

ErrorOr<File::Position> File::get_position() {
  FileLock lock(this);
  auto offset = tell_unlocked();
  if (!offset.has_value())
    return Error(offset.error());
  return Position{offset.value(), mbstate};
}

ErrorOr<int> File::set_position(const Position &position) {
  FileLock lock(this);
  auto result = seek_unlocked(position.offset, SEEK_SET);
  if (result.has_value())
    mbstate = wide_output_state = position.state;
  return result;
}

int File::flush_unlocked(FlushMode flush_mode) {
  if (prev_op == FileOp::WRITE && wide_size) {
    int error = flush_wide_unlocked();
    if (error)
      return error;
  }
  if (prev_op == FileOp::WRITE && pos > 0) {
    FileIOResult buf_result(0);
    size_t consumed = 0;
    {
      cpp::scope_exit commit([&] {
        for (size_t i = consumed; i < pos; ++i)
          buf[i - consumed] = buf[i];
        pos -= consumed;
      });
      buf_result =
          write_all(platform_write, get_backend(), buf, pos, &consumed);
    }
    if (buf_result.has_error() || pos > 0) {
      err = true;
      return buf_result.error ? buf_result.error : EIO;
    }
  } else if (prev_op == FileOp::READ) {
    if (flush_mode == FlushMode::ALL && eof)
      return 0;
    size_t unread = read_limit - pos + wide_pushback_bytes +
                    wide_lookahead_bytes + (byte_pushback != EOF);
    // With no offset adjustment or backend work, a synchronized byte stream
    // needs no seekability probe. Retain the probe when ESPIPE must preserve
    // wide input history or suppress a backend flush.
    if (unread > 0 || (flush_mode == FlushMode::ALL &&
                       (wide_input_bytes != 0 || platform_flush))) {
      auto result =
          platform_seek(get_backend(), -static_cast<off_t>(unread), SEEK_CUR);
      // Global flushing applies only where input synchronization is defined.
      // Leave nonseekable input, including pushback and conversion state,
      // untouched. Explicit fflush(stream) retains its discard policy.
      if (!result.has_value() && result.error() == ESPIPE &&
          flush_mode == FlushMode::ALL)
        return 0;
      // Preserve the nonseekable-stream policy, but do not discard unread
      // input when synchronization of a seekable stream actually fails.
      if (!result.has_value() && result.error() != ESPIPE) {
        err = true;
        return result.error();
      }
    }
    pos = read_limit = 0;
    byte_pushback = EOF;
    wide_pushback_bytes = 0;
    wide_lookahead_bytes = 0;
    wide_input_bytes = 0;
  }
  if (platform_flush) {
    int error = platform_flush(get_backend());
    if (error)
      err = true;
    return error;
  }
  return 0;
}

int File::set_buffer(void *buffer, size_t size, int buffer_mode) {
  // We do not need to lock the file as this method should be called before
  // other operations are performed on the file.
  if (buffer != nullptr && size == 0)
    return EINVAL;

  switch (buffer_mode) {
  case _IOFBF:
  case _IOLBF:
  case _IONBF:
    break;
  default:
    return EINVAL;
  }

  // A null buffer requests library-owned storage. A zero size must not
  // silently turn line or full buffering into unbuffered output.
  if (buffer == nullptr && size == 0 && buffer_mode != _IONBF)
    size = BUFSIZ;

  if (buffer == nullptr && size != 0 && buffer_mode != _IONBF) {
    // We exclude the case of buffer_mode == _IONBF in this branch
    // because we don't need to allocate buffer in such a case.
    if (own_buf) {
      // This is one of the places where a C allocation function is used
      // as C++ does not have an equivalent of realloc.
      auto *new_buf = reinterpret_cast<uint8_t *>(realloc(buf, size));
      if (new_buf == nullptr)
        return ENOMEM;
      buf = new_buf;
    } else {
      AllocChecker ac;
      auto *new_buf = new (ac) uint8_t[size];
      if (!ac)
        return ENOMEM;
      buf = new_buf;
      own_buf = true;
    }
    bufsize = size;
  } else {
    if (own_buf)
      delete[] buf;
    if (buffer_mode != _IONBF) {
      buf = static_cast<uint8_t *>(buffer);
      bufsize = size;
    } else {
      // We don't need any buffer.
      buf = nullptr;
      bufsize = 0;
    }
    own_buf = false;
  }
  bufmode = buffer_mode;
  delete[] wide_output;
  wide_output = nullptr;
  wide_capacity = wide_size = wide_prefix = 0;
  adjust_buf();
  return 0;
}

File::ModeFlags File::mode_flags(const char *mode) {
  // First character in |mode| should be 'a', 'r' or 'w'.
  if (*mode != 'a' && *mode != 'r' && *mode != 'w')
    return 0;

  // There should be exaclty one main mode ('a', 'r' or 'w') character.
  // If there are more than one main mode characters listed, then
  // we will consider |mode| as incorrect and return 0;
  int main_mode_count = 0;

  ModeFlags flags = 0;
  for (; *mode != '\0'; ++mode) {
    switch (*mode) {
    case 'r':
      flags |= static_cast<ModeFlags>(OpenMode::READ);
      ++main_mode_count;
      break;
    case 'w':
      flags |= static_cast<ModeFlags>(OpenMode::WRITE);
      ++main_mode_count;
      break;
    case '+':
      flags |= static_cast<ModeFlags>(OpenMode::PLUS);
      break;
    case 'b':
      flags |= static_cast<ModeFlags>(ContentType::BINARY);
      break;
    case 'a':
      flags |= static_cast<ModeFlags>(OpenMode::APPEND);
      ++main_mode_count;
      break;
    case 'x':
      flags |= static_cast<ModeFlags>(CreateType::EXCLUSIVE);
      break;
    case 'e':
      flags |= static_cast<ModeFlags>(OpenMode::CLOEXEC);
      break;
    default:
      return 0;
    }
  }

  if (main_mode_count != 1)
    return 0;

  return flags;
}

internal::RestartableConverter File::wide_converter() const {
#ifdef LIBC_FULL_BUILD
  if (wide_category && wide_category->chinese_encoding)
    return internal::RestartableConverter(*wide_category->chinese_encoding);
#endif
  return internal::RestartableConverter(wide_utf8);
}

ErrorOr<size_t> File::encode_wide(wchar_t wc, uint8_t *bytes,
                                  internal::mbstate &state) const {
  return wide_converter().encode(
      uint32_t(wc), {bytes, internal::MAX_LOCALE_CHARACTER_BYTES}, state);
}

ErrorOr<size_t> File::pending_wide_bytes() const {
  auto state = wide_output_state;
  size_t size = 0;
  for (size_t i = 0; i < wide_size; ++i) {
    uint8_t bytes[internal::MAX_LOCALE_CHARACTER_BYTES];
    auto encoded = encode_wide(wide_output[i], bytes, state);
    if (!encoded)
      return Error(encoded.error());
    if (__builtin_add_overflow(size, *encoded, &size))
      return Error(EOVERFLOW);
  }
  return size - wide_prefix;
}

int File::flush_wide_unlocked() {
  while (wide_size) {
    uint8_t bytes[256];
    size_t ends[256];
    internal::mbstate states[256];
    auto state = wide_output_state;
    size_t length = 0, characters = 0;
    while (characters < wide_size &&
           length <= sizeof(bytes) - internal::MAX_LOCALE_CHARACTER_BYTES) {
      uint8_t encoded[internal::MAX_LOCALE_CHARACTER_BYTES];
      auto result = encode_wide(wide_output[characters], encoded, state);
      if (!result) {
        err = true;
        return result.error();
      }
      size_t size = *result;
      size_t skip = characters == 0 ? wide_prefix : 0;
      inline_memcpy(bytes + length, encoded + skip, size - skip);
      length += size - skip;
      states[characters] = state;
      ends[characters++] = length;
    }
    FileIOResult result(0);
    size_t consumed = 0;
    {
      cpp::scope_exit commit([&] {
        size_t complete = 0;
        while (complete < characters && ends[complete] <= consumed)
          ++complete;
        if (complete)
          wide_output_state = states[complete - 1];
        // Keep an incomplete character without replaying its written prefix,
        // including when the next backend call unwinds.
        wide_prefix =
            complete ? consumed - ends[complete - 1] : wide_prefix + consumed;
        for (size_t i = complete; i < wide_size; ++i)
          wide_output[i - complete] = wide_output[i];
        wide_size -= complete;
        if (!wide_size)
          wide_prefix = 0;
      });
      result =
          write_all(platform_write, get_backend(), bytes, length, &consumed);
    }
    if (result.has_error() || consumed != length) {
      err = true;
      return result.has_error() ? result.error : EIO;
    }
  }
  return 0;
}

FileIOResult File::write_unlocked(const wchar_t *ws, size_t len) {
  return write_wide_unlocked(ws, len, false);
}

FileIOResult File::write_wide_unlocked(const wchar_t *ws, size_t len,
                                      bool diagnostic) {
  initialize_buffer_mode_unlocked();
  switch (orientation) {
  case Orientation::BYTE:
    err = true;
    return {0, EINVAL};
  case Orientation::UNORIENTED:
    if (try_set_orientation_unlocked(Orientation::WIDE) != Orientation::WIDE)
      return {0, ENOMEM};
    break;
  case Orientation::WIDE:
    break;
  }
  if (!len)
    return size_t(0);
  if (!write_allowed()) {
    err = true;
    return {0, EBADF};
  }
  if (platform_wide_write) {
    begin_output();
    auto result = platform_wide_write(get_backend(), ws, len);
    if (result.has_error() || result.value != len) {
      err = true;
      if (!result.has_error())
        result.error = EIO;
    }
    return result;
  }
  if (bufmode != _IONBF && !wide_output) {
    size_t capacity = bufsize / sizeof(wchar_t);
    if (!capacity)
      capacity = 1;
    AllocChecker ac;
    wchar_t *storage = new (ac) wchar_t[capacity];
    if (!ac) {
      err = true;
      return {0, ENOMEM};
    }
    wide_output = storage;
    wide_capacity = capacity;
  }
  begin_output();

  size_t written = 0;
  for (size_t i = 0; i < len; ++i) {
    uint8_t buffer[internal::MAX_LOCALE_CHARACTER_BYTES];
    auto next_state = mbstate;
    auto encoded = encode_wide(ws[i], buffer, next_state);
    if (!encoded.has_value()) {
      err = true;
      return {written, encoded.error()};
    }
    if (bufmode == _IONBF) {
      auto result = write_unlocked_impl(buffer, encoded.value());
      if (result.has_error())
        return {written, result.error};
      if (result.value != encoded.value()) {
        err = true;
        return {written, EIO};
      }
      mbstate = wide_output_state = next_state;
    } else {
      if (wide_size == wide_capacity) {
        int error = flush_wide_unlocked();
        if (error)
          return {written, error};
      }
      if (!wide_size)
        wide_output_state = mbstate;
      wide_output[wide_size++] = ws[i];
      mbstate = next_state;
      if (bufmode == _IOLBF && ws[i] == L'\n') {
        int error = flush_unlocked();
        if (error)
          // An empty queue proves this character was fully emitted, even
          // when the backend or final flush callback also reported an error.
          return {written + (diagnostic && !wide_size ? 1 : 0), error};
      }
    }
    ++written;
  }
  return {written, 0};
}

FileIOResult File::peek_wide_unlocked(wchar_t *wc) {
  if (wide_pushback_bytes) {
    *wc = wide_pushback;
    return size_t(1);
  }
  if (wide_lookahead_bytes) {
    *wc = wide_lookahead;
    return size_t(1);
  }
  auto before = mbstate;
  auto result = read_unlocked(wc, 1);
  if (result.value == 1) {
    wide_lookahead = *wc;
    wide_lookahead_bytes = wide_input_bytes;
    wide_lookahead_state = mbstate;
    mbstate = before;
  }
  return result;
}

FileIOResult File::read_unlocked(wchar_t *ws, size_t len) {
  switch (orientation) {
  case Orientation::BYTE:
    err = true;
    return {0, EINVAL};
  case Orientation::UNORIENTED:
    if (try_set_orientation_unlocked(Orientation::WIDE) != Orientation::WIDE)
      return {0, ENOMEM};
    break;
  case Orientation::WIDE:
    break;
  }

  size_t read_count = 0;
  for (size_t i = 0; i < len; ++i) {
    if (wide_pushback_bytes != 0) {
      ws[i] = wide_pushback;
      mbstate = wide_pushback_after;
      wide_pushback_bytes = 0;
      wide_input_bytes = 0;
      ++read_count;
      continue;
    }
    if (wide_lookahead_bytes != 0) {
      ws[i] = wide_lookahead;
      wide_input_before = mbstate;
      wide_input_bytes = wide_lookahead_bytes;
      mbstate = wide_lookahead_state;
      wide_lookahead_bytes = 0;
      ++read_count;
      continue;
    }
    auto converter = wide_converter();
    wide_input_before = mbstate;
    wide_input_bytes = 0;
    while (true) {
      uint8_t byte;
      auto read_res = read_unlocked_impl(&byte, 1);
      if (read_res.has_error())
        return {read_count, read_res.error};
      if (read_res.value == 0) { // EOF
        if (converter.boundary(mbstate))
          return {read_count, 0};
        err = true;
        return {read_count, EILSEQ}; // Incomplete character at EOF
      }
      if (__builtin_add_overflow(wide_input_bytes, size_t(1),
                                 &wide_input_bytes)) {
        err = true;
        return {read_count, EOVERFLOW};
      }
      uint32_t scalar;
      auto decoded = converter.decode(&scalar, {&byte, 1}, mbstate);
      if (!decoded) {
        err = true;
        return {read_count, decoded.error()};
      }
      if (*decoded != size_t(-2)) {
        ws[i] = static_cast<wchar_t>(scalar);
        break;
      }
    }
    ++read_count;
  }
  return {read_count, 0};
}

ErrorOr<wint_t> File::ungetwc_unlocked(wint_t wc) {
  // There is no meaning to unget if:
  // 1. You are trying to push back EOF.
  // 2. Read operations are not allowed on this file.
  // 3. Pending output has not been synchronized.
  if (wc == WEOF || !read_allowed() ||
      (prev_op == FileOp::WRITE && (pos || wide_size)))
    return WEOF;
  switch (orientation) {
  case Orientation::BYTE:
    err = true;
    return WEOF;
  case Orientation::UNORIENTED:
    if (try_set_orientation_unlocked(Orientation::WIDE) != Orientation::WIDE)
      return Error(ENOMEM);
    break;
  case Orientation::WIDE:
    break;
  }

  if (wide_pushback_bytes != 0)
    return WEOF;

  uint8_t mb_buf[internal::MAX_LOCALE_CHARACTER_BYTES];
  auto state = mbstate;
  auto result = encode_wide(static_cast<wchar_t>(wc), mb_buf, state);
  if (!result.has_value())
    return Error(result.error());

  wide_pushback = static_cast<wchar_t>(wc);
  wide_pushback_after = mbstate;
  wide_pushback_bytes = wide_input_bytes ? wide_input_bytes : result.value();
  if (wide_input_bytes)
    mbstate = wide_input_before;
  prev_op = FileOp::READ;
  eof = false;
  return wc;
}

} // namespace LIBC_NAMESPACE_DECL
