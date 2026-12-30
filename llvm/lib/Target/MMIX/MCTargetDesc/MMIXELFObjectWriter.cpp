//===-- MMIXELFObjectWriter.cpp - MMIX ELF writer ------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "MMIXFixupKinds.h"
#include "MMIXMCTargetDesc.h"
#include "llvm/ADT/Twine.h"
#include "llvm/BinaryFormat/ELF.h"
#include "llvm/MC/MCELFObjectWriter.h"
#include "llvm/MC/MCFixup.h"
#include "llvm/MC/MCValue.h"

using namespace llvm;

namespace {

class MMIXELFObjectWriter : public MCELFObjectTargetWriter {
  unsigned rejectRelocation(const MCFixup &Fixup, const Twine &Message) const {
    reportError(Fixup.getLoc(), Message);
    // MCAssembler suppresses object emission after an error, so this recovery
    // value cannot become a relocation record.
    return 0;
  }

public:
  MMIXELFObjectWriter()
      : MCELFObjectTargetWriter(
            /*Is64Bit=*/true, ELF::ELFOSABI_NONE, ELF::EM_MMIX,
            /*HasRelocationAddend=*/true, /*ABIVersion=*/0) {}

protected:
  bool needsRelocateWithSymbol(const MCValue &, unsigned Type) const override {
    return Type == ELF::R_MMIX_CALL_PC64 || Type == ELF::R_MMIX_GOT_PC64 ||
           Type == ELF::R_MMIX_TLSGD_PC64 || Type == ELF::R_MMIX_TLSLD_PC64 ||
           Type == ELF::R_MMIX_GOTTPREL_PC64 || Type == ELF::R_MMIX_DTPOFF64 ||
           (Type >= ELF::R_MMIX_TPREL_LO16 && Type <= ELF::R_MMIX_TPREL_HI16);
  }

  unsigned getRelocType(const MCFixup &Fixup, const MCValue &,
                        bool IsPCRel) const override {
    unsigned AbsoluteType;
    unsigned PCRelativeType;
    switch (Fixup.getKind()) {
    case MMIX::fixup_mmix_call_pc64:
      return ELF::R_MMIX_CALL_PC64;
    case MMIX::fixup_mmix_got_pc64:
      return ELF::R_MMIX_GOT_PC64;
    case MMIX::fixup_mmix_tlsgd_pc64:
      return ELF::R_MMIX_TLSGD_PC64;
    case MMIX::fixup_mmix_tlsld_pc64:
      return ELF::R_MMIX_TLSLD_PC64;
    case MMIX::fixup_mmix_gottprel_pc64:
      return ELF::R_MMIX_GOTTPREL_PC64;
    case MMIX::fixup_mmix_dtpoff64:
      return ELF::R_MMIX_DTPOFF64;
    case MMIX::fixup_mmix_tprel_lo:
      return ELF::R_MMIX_TPREL_LO16;
    case MMIX::fixup_mmix_tprel_ml:
      return ELF::R_MMIX_TPREL_ML16;
    case MMIX::fixup_mmix_tprel_mh:
      return ELF::R_MMIX_TPREL_MH16;
    case MMIX::fixup_mmix_tprel_hi:
      return ELF::R_MMIX_TPREL_HI16;
    case FK_Data_1:
      AbsoluteType = ELF::R_MMIX_8;
      PCRelativeType = ELF::R_MMIX_PC_8;
      break;
    case FK_Data_2:
      AbsoluteType = ELF::R_MMIX_16;
      PCRelativeType = ELF::R_MMIX_PC_16;
      break;
    case FK_Data_4:
      AbsoluteType = ELF::R_MMIX_32;
      PCRelativeType = ELF::R_MMIX_PC_32;
      break;
    case FK_Data_8:
      AbsoluteType = ELF::R_MMIX_64;
      PCRelativeType = ELF::R_MMIX_PC_64;
      break;
    case MMIX::fixup_mmix_branch_forward:
      return rejectRelocation(
          Fixup, "MMIX 16-bit forward PC-relative instruction relocation "
                 "is not implemented");
    case MMIX::fixup_mmix_branch_backward:
      return rejectRelocation(
          Fixup, "MMIX 16-bit backward PC-relative instruction relocation "
                 "is not implemented");
    case MMIX::fixup_mmix_jump_forward:
      return rejectRelocation(
          Fixup, "MMIX 24-bit forward PC-relative instruction relocation "
                 "is not implemented");
    case MMIX::fixup_mmix_jump_backward:
      return rejectRelocation(
          Fixup, "MMIX 24-bit backward PC-relative instruction relocation "
                 "is not implemented");
    case MMIX::fixup_mmix_addr19:
    case MMIX::fixup_mmix_addr27: {
      const char *Field = Fixup.getKind() == MMIX::fixup_mmix_addr19
                              ? "19-bit"
                              : "27-bit";
      if (!IsPCRel)
        return rejectRelocation(
            Fixup, Twine("MMIX ") + Field +
                       " terminal control relocation must be PC-relative");
      return Fixup.getKind() == MMIX::fixup_mmix_addr19
                 ? ELF::R_MMIX_ADDR19
                 : ELF::R_MMIX_ADDR27;
    }
    case MMIX::fixup_mmix_call:
    case MMIX::fixup_mmix_direction_neutral_call:
      if (!IsPCRel)
        return rejectRelocation(
            Fixup, "MMIX stubbable call relocation must be PC-relative");
      return ELF::R_MMIX_PUSHJ_STUBBABLE;
    case MMIX::fixup_mmix_geta:
      return ELF::R_MMIX_GETA;
    case MMIX::fixup_mmix_data_24:
    case MMIX::fixup_mmix_pcrel_24:
      return Fixup.getKind() == MMIX::fixup_mmix_pcrel_24
                 ? ELF::R_MMIX_PC_24
                 : ELF::R_MMIX_24;
    default:
      return rejectRelocation(Fixup, "MMIX ELF relocation is not implemented");
    }

    return IsPCRel ? PCRelativeType : AbsoluteType;
  }
};

} // namespace

std::unique_ptr<MCObjectTargetWriter> llvm::createMMIXELFObjectWriter() {
  return std::make_unique<MMIXELFObjectWriter>();
}
