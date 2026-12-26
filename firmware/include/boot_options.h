// Decides what the startup code does with the option bytes. No register access,
// so test/test_boot_options runs it on the PC. can_boot.cpp is the hardware side.
#pragma once

#include <stdint.h>

namespace boot_options {

// FLASH_OPTR, RM0440 5.7.8.
constexpr uint32_t kRdp = 0xFFu;
constexpr uint32_t kRdpLevel0 = 0xAAu;
constexpr uint32_t kNBoot1 = 1u << 23;
constexpr uint32_t kNSwBoot0 = 1u << 26;
constexpr uint32_t kNBoot0 = 1u << 27;
constexpr uint32_t kDefined = 0x7F8F77FFu;  // every bit that is not reserved

enum class Status : uint8_t {
  NotRun,
  Kept,           // the option bytes were already right
  Refused,        // not a state this code may write from
  ProgramFailed,  // the flash controller refused or timed out
  VerifyFailed,   // written, but reads back wrong: do not remove power, use SWD
  LaunchFailed,   // written, but the chip did not reset
};

struct Decision {
  Status status;   // Kept or Refused if nothing is to be written
  bool write;
  uint32_t optr;
};

// Button up: boot the application whatever D4 does (nSWBOOT0 0, nBOOT0 1).
// Button held: let the D4 pin choose (nSWBOOT0 1), which the button holds high.
inline Decision decide(uint32_t optr, bool optverr, bool boot_lock, bool button)
{
  // Writing options also rewrites RDP and PCROP from the registers. After a
  // corrupted load those hold read protection and full PCROP, and writing them
  // back would make that permanent. RDP other than level 0 is never touched.
  // With nBOOT1 0 or BOOT_LOCK 1 the button cannot reach the ROM bootloader.
  if (optverr || boot_lock || (optr & kRdp) != kRdpLevel0 || !(optr & kNBoot1)) {
    return {Status::Refused, false, optr};
  }
  // Already following the pin. Writing here would loop if the button is stuck.
  if (button && (optr & kNSwBoot0)) {
    return {Status::Kept, false, optr};
  }
  const uint32_t want = button ? (optr | kNBoot0 | kNSwBoot0) : ((optr | kNBoot0) & ~kNSwBoot0);
  return {Status::Kept, want != optr, want};
}

// The option word and its complement as stored in flash, RM0440 table 31.
inline bool stored_ok(uint32_t word, uint32_t complement, uint32_t want)
{
  return ((word ^ want) & kDefined) == 0 && ((complement ^ ~want) & kDefined) == 0;
}

// Hw: optr(), optverr(), boot_lock(), button(), program(want), stored(want),
// launch(). launch() resets the chip, so it returns only if it failed.
template <class Hw>
Status run(Hw &hw)
{
  const Decision d = decide(hw.optr(), hw.optverr(), hw.boot_lock(), hw.button());
  if (!d.write) {
    return d.status;
  }
  if (!hw.program(d.optr)) {
    return Status::ProgramFailed;
  }
  // Launch only what is really in flash, or a failed write would reset forever.
  if (!hw.stored(d.optr)) {
    return Status::VerifyFailed;
  }
  hw.launch();
  return Status::LaunchFailed;
}

}  // namespace boot_options
