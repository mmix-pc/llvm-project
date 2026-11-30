Stream error indicator extension
===============================

``void __fseterr(FILE *stream)``, declared in ``<stdio_ext.h>``, sets the
error indicator of a valid, open stream. It does not perform I/O, flush or
replace the stream, alter its position, discard buffered data or pushback,
change its orientation, or change the end-of-file indicator or ``errno``.
Repeated calls have the same effect as one call. ``ferror`` then returns
nonzero; ``clearerr`` clears both error and end-of-file indicators as usual.

The operation follows the stream's implicit locking policy. If the caller
selects ``FSETLOCKING_BYCALLER``, the caller must provide synchronization.
The operation does not introduce a cancellation point. It is not an ISO C or
POSIX interface and does not expose the private ``FILE`` representation.
Gnulib can use its existing ``HAVE___FSETERR`` adapter for this extension.
