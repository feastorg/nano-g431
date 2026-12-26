// Runs the startup logic against a model of the option bytes, on the PC:
//   pio test -e native
// The model follows RM0440 tables 5 and 31 and section 5.4.2. It proves the
// logic, not the register writes in can_boot.cpp or the chip.
#include <unity.h>

#include <initializer_list>

#include "boot_options.h"

using namespace boot_options;

namespace {

constexpr uint32_t kFactory = 0xFFEFF8AA;  // RM0440 5.4.1
constexpr uint32_t kFollowPin = kFactory;
constexpr uint32_t kRunApp = kFactory & ~kNSwBoot0;

enum class Boots { Application, Rom, Sram };

// RM0440 table 5.
Boots boots(uint32_t optr, bool lock, bool d4_high)
{
  const bool boot0 = (optr & kNSwBoot0) ? d4_high : !(optr & kNBoot0);
  if (lock || !boot0) {
    return Boots::Application;
  }
  return (optr & kNBoot1) ? Boots::Rom : Boots::Sram;
}

struct PowerCut {};
struct Reset {};

struct Chip {
  uint32_t flash;          // the first option word, as stored
  bool user_ok = true;     // that word and its complement match
  bool rest_ok = true;     // so do the PCROP, WRP and SEC words
  uint32_t loaded;         // what the chip loaded at its last option load
  bool lock = false;
  bool button_held = false;
  bool write_fails = false;
  bool write_lost = false;  // reports success, stores nothing
  int cut_at = 0;           // cut power at this step; 0 is never
  int step = 0;
  int writes = 0;

  explicit Chip(uint32_t optr) : flash(optr), loaded(optr) {}

  void at_step()
  {
    if (++step == cut_at) {
      throw PowerCut{};
    }
  }

  // Each word is checked by itself (RM0440 5.4.2). A bad first word loads as all
  // ones, BOR 0 and RDP level 1; a bad PCROP word protects all flash.
  void power_on() { loaded = user_ok ? flash : 0xFFFFF8FF; }
  bool application_runs() const { return user_ok && rest_ok; }

  uint32_t optr() { return loaded; }
  bool optverr() { return !user_ok || !rest_ok; }
  bool boot_lock() { return lock; }
  bool button() { return button_held; }
  bool program(uint32_t want)
  {
    at_step();  // 1: before the write
    writes++;
    if (write_fails) {
      return false;
    }
    if (write_lost) {
      return true;
    }
    user_ok = rest_ok = false;
    at_step();  // 2: erased, no word programmed
    flash = want;
    user_ok = true;
    at_step();  // 3: only the first word programmed; the manual gives no order
    rest_ok = true;
    at_step();  // 4: after it, before the launch
    return true;
  }
  bool stored(uint32_t want) { return user_ok && stored_ok(flash, ~flash, want); }
  void launch()
  {
    loaded = flash;
    throw Reset{};
  }
};

// Resets until the chip settles: the application runs on, or the ROM starts.
Boots settle(Chip &chip, bool can_high)
{
  for (int i = 0; i < 5; i++) {
    const Boots b = boots(chip.loaded, chip.lock, can_high || chip.button_held);
    if (b != Boots::Application) {
      return b;
    }
    try {
      run(chip);
      return Boots::Application;
    } catch (Reset &) {
    }
  }
  TEST_FAIL_MESSAGE("reset loop");
  return Boots::Application;
}

// Every value of the bits that matter, with the rest at two different values.
template <class F>
void for_each_state(F f)
{
  for (uint32_t rest : {kFactory, 0xAA000000u & ~kDefined, 0x5A0A2300u}) {
    for (uint32_t rdp : {0xAAu, 0xCCu, 0xFFu, 0x00u}) {
      for (int bits = 0; bits < 8; bits++) {
        uint32_t optr = (rest & ~(kRdp | kNBoot0 | kNSwBoot0 | kNBoot1)) | rdp;
        optr |= (bits & 1 ? kNBoot0 : 0) | (bits & 2 ? kNSwBoot0 : 0) | (bits & 4 ? kNBoot1 : 0);
        for (int flags = 0; flags < 8; flags++) {
          f(optr, flags & 1, flags & 2, flags & 4);
        }
      }
    }
  }
}

void test_every_state()
{
  for_each_state([](uint32_t optr, bool optverr, bool lock, bool button) {
    const Decision d = decide(optr, optverr, lock, button);
    const uint32_t both = kNBoot0 | kNSwBoot0;
    TEST_ASSERT_EQUAL_HEX32(optr & ~both, d.optr & ~both);  // RDP and the rest unchanged
    TEST_ASSERT_EQUAL(d.optr != optr, d.write);             // never a write for nothing
    if (optverr || lock || (optr & kRdp) != 0xAA || !(optr & kNBoot1)) {
      TEST_ASSERT_FALSE(d.write);
      TEST_ASSERT_TRUE(d.status == Status::Refused);
      return;
    }
    TEST_ASSERT_TRUE(d.status == Status::Kept);
    TEST_ASSERT_TRUE(!d.write || (d.optr & kNBoot0));  // 0 would mean the ROM, always
    if (button) {
      TEST_ASSERT_TRUE(boots(d.optr, lock, true) == Boots::Rom);
      TEST_ASSERT_EQUAL(!(optr & kNSwBoot0), d.write);
    } else {
      TEST_ASSERT_TRUE(boots(d.optr, lock, true) == Boots::Application);
      TEST_ASSERT_TRUE(boots(d.optr, lock, false) == Boots::Application);
    }
  });
}

void test_known_values()
{
  TEST_ASSERT_EQUAL_HEX32(0xFBEFF8AA, decide(kFactory, false, false, false).optr);
  TEST_ASSERT_EQUAL_HEX32(0xFFEFF8AA, decide(0xFBEFF8AA, false, false, true).optr);
}

void test_stored_ok()
{
  TEST_ASSERT_TRUE(stored_ok(kRunApp, ~kRunApp, kRunApp));
  for (int bit = 0; bit < 32; bit++) {
    const uint32_t flip = 1u << bit;
    const bool reserved = !(kDefined & flip);
    TEST_ASSERT_EQUAL(reserved, stored_ok(kRunApp ^ flip, ~kRunApp, kRunApp));
    TEST_ASSERT_EQUAL(reserved, stored_ok(kRunApp, ~kRunApp ^ flip, kRunApp));
  }
}

// One write at most, however often the board restarts, even with a stuck button
// that reaches PC13 but not PB8.
void test_no_wear()
{
  for (uint32_t start : {kFollowPin, kRunApp, kFactory & ~kNBoot0, kRunApp & ~kNBoot0}) {
    for (bool button : {false, true}) {
      Chip chip(start);
      chip.button_held = button;
      for (int i = 0; i < 20; i++) {
        try {
          run(chip);
        } catch (Reset &) {
        }
        chip.power_on();
      }
      TEST_ASSERT_LESS_OR_EQUAL(1, chip.writes);
    }
  }
}

void test_failed_write_does_not_reset()
{
  Chip refused(kFollowPin);
  refused.write_fails = true;
  TEST_ASSERT_TRUE(run(refused) == Status::ProgramFailed);
  Chip lost(kFollowPin);
  lost.write_lost = true;
  TEST_ASSERT_TRUE(run(lost) == Status::VerifyFailed);
}

void test_update_cycle_with_can()
{
  Chip chip(kFollowPin);
  TEST_ASSERT_TRUE(settle(chip, true) == Boots::Rom);  // new board on a carrier
  try {
    run(chip);  // the ROM starts the new application without a reset
  } catch (Reset &) {
  }
  TEST_ASSERT_TRUE(settle(chip, true) == Boots::Application);
  chip.button_held = true;
  TEST_ASSERT_TRUE(settle(chip, true) == Boots::Rom);
  chip.button_held = false;
  TEST_ASSERT_TRUE(settle(chip, true) == Boots::Rom);  // interrupted update: still the ROM
}

// Cut power, or reset, at each step of both writes. Before and after the write
// nothing is lost. During it the application is, and the button may be too: the
// last case asserts that, so that nobody reads this as safe.
void test_power_cuts()
{
  for (uint32_t start : {kFollowPin, kRunApp}) {
    for (bool button : {false, true}) {
      for (int cut = 1; cut <= 4; cut++) {
        Chip chip(start);
        chip.button_held = button;
        chip.cut_at = cut;
        bool was_cut = false;
        try {
          run(chip);
        } catch (PowerCut &) {
          was_cut = true;
        }
        const bool writes = button == (start == kRunApp);
        TEST_ASSERT_EQUAL(writes, was_cut);
        chip.cut_at = 0;
        chip.power_on();

        if (was_cut && (cut == 2 || cut == 3)) {
          TEST_ASSERT_FALSE(chip.application_runs());
          // If any of it does run, it must not write the defaults back.
          TEST_ASSERT_TRUE(run(chip) == Status::Refused);
          TEST_ASSERT_EQUAL(1, chip.writes);
          // The button reaches the ROM (if BOOT_LOCK loads as 0, which the manual
          // does not say), except when nSWBOOT0 0 is all that was stored: SWD only.
          const bool swd_only = cut == 3 && !button;
          TEST_ASSERT_TRUE(boots(chip.loaded, false, true) ==
                           (swd_only ? Boots::Application : Boots::Rom));
          continue;
        }
        TEST_ASSERT_TRUE(chip.application_runs());
        chip.button_held = true;
        TEST_ASSERT_TRUE(settle(chip, false) == Boots::Rom);
        chip.power_on();
        chip.button_held = false;
        TEST_ASSERT_TRUE(settle(chip, false) == Boots::Application);
      }
    }
  }
}

}  // namespace

void setUp() {}
void tearDown() {}

int main()
{
  UNITY_BEGIN();
  RUN_TEST(test_every_state);
  RUN_TEST(test_known_values);
  RUN_TEST(test_stored_ok);
  RUN_TEST(test_no_wear);
  RUN_TEST(test_failed_write_does_not_reset);
  RUN_TEST(test_update_cycle_with_can);
  RUN_TEST(test_power_cuts);
  return UNITY_END();
}
