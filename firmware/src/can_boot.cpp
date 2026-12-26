// Startup code for a board with CAN, or any pull-up, on D4 (PB8, BOOT0).
//
// NOT YET RUN ON A BOARD. It writes the chip's option bytes, so do the first
// test in the order given under "Firmware" in the README, with SWD connected.
//
// Built only with NANO_G431_CAN_BOOT. It runs before any constructor and before
// the clock setup, so a sketch that crashes later, or a crystal that does not
// start, does not stop the BOOT button from reaching the ROM bootloader.
//
// Do not remove power or press RESET while the option bytes are being written
// (two page erases and the programming, about 50 ms, only when the bits have to
// change). It loses the application, and may leave SWD as the only way in, to
// erase the chip: see the README.
#include "can_boot.h"

boot_options::Status can_boot_status = boot_options::Status::NotRun;

#ifdef NANO_G431_CAN_BOOT

#include "stm32g4xx_hal.h"

// The PC tests use these constants, so check them here against ST's header.
static_assert(boot_options::kRdp == FLASH_OPTR_RDP, "RDP");
static_assert(boot_options::kRdpLevel0 == OB_RDP_LEVEL_0, "RDP level 0");
static_assert(boot_options::kNBoot0 == FLASH_OPTR_nBOOT0, "nBOOT0");
static_assert(boot_options::kNBoot1 == FLASH_OPTR_nBOOT1, "nBOOT1");
static_assert(boot_options::kNSwBoot0 == FLASH_OPTR_nSWBOOT0, "nSWBOOT0");
static_assert(boot_options::kDefined ==
                  (FLASH_OPTR_IRHEN | FLASH_OPTR_NRST_MODE | FLASH_OPTR_nBOOT0 | FLASH_OPTR_nSWBOOT0 |
                   FLASH_OPTR_CCMSRAM_RST | FLASH_OPTR_SRAM_PE | FLASH_OPTR_nBOOT1 | FLASH_OPTR_WWDG_SW |
                   FLASH_OPTR_IWDG_STDBY | FLASH_OPTR_IWDG_STOP | FLASH_OPTR_IWDG_SW |
                   FLASH_OPTR_nRST_SHDW | FLASH_OPTR_nRST_STDBY | FLASH_OPTR_nRST_STOP |
                   FLASH_OPTR_BOR_LEV | FLASH_OPTR_RDP),
              "defined option bits");

namespace {

constexpr uint32_t kSampleMs = 20;
constexpr uint32_t kFlashTimeoutMs = 500;
constexpr uint32_t kUserOptions = 0x1FFF7800;  // in flash, RM0440 table 31
constexpr uint32_t kErrors = FLASH_SR_OPERR | FLASH_SR_PROGERR | FLASH_SR_WRPERR | FLASH_SR_PGAERR |
                             FLASH_SR_SIZERR | FLASH_SR_PGSERR | FLASH_SR_MISERR | FLASH_SR_FASTERR;

void wait_ms(uint32_t ms)
{
  const uint32_t start = DWT->CYCCNT;
  while (DWT->CYCCNT - start < ms * (SystemCoreClock / 1000)) {
  }
}

bool flash_idle()
{
  for (uint32_t ms = 0; FLASH->SR & FLASH_SR_BSY; ms++) {
    if (ms >= kFlashTimeoutMs) {
      return false;
    }
    wait_ms(1);
  }
  return true;
}

struct Chip {
  uint32_t optr() { return FLASH->OPTR; }
  bool optverr() { return FLASH->SR & FLASH_SR_OPTVERR; }
  bool boot_lock() { return FLASH->SEC1R & FLASH_SEC1R_BOOT_LOCK; }

  // Pressed means high for the whole 20 ms.
  bool button()
  {
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOCEN;
    (void)RCC->AHB2ENR;
    GPIOC->PUPDR = (GPIOC->PUPDR & ~GPIO_PUPDR_PUPD13) | GPIO_PUPDR_PUPD13_1;
    GPIOC->MODER &= ~GPIO_MODER_MODE13;
    bool pressed = true;
    for (uint32_t ms = 0; ms < kSampleMs; ms++) {
      wait_ms(1);
      pressed = pressed && (GPIOC->IDR & GPIO_IDR_ID13);
    }
    return pressed;
  }

  // RM0440 5.4.2, "Modifying user options".
  bool program(uint32_t want)
  {
    if (!flash_idle()) {
      return false;
    }
    FLASH->SR = kErrors;
    if (FLASH->CR & FLASH_CR_LOCK) {
      FLASH->KEYR = FLASH_KEY1;
      FLASH->KEYR = FLASH_KEY2;
    }
    if (FLASH->CR & FLASH_CR_OPTLOCK) {
      FLASH->OPTKEYR = FLASH_OPTKEY1;
      FLASH->OPTKEYR = FLASH_OPTKEY2;
    }
    if (FLASH->CR & (FLASH_CR_LOCK | FLASH_CR_OPTLOCK)) {
      return false;
    }
    FLASH->OPTR = want;
    if ((FLASH->OPTR ^ want) & boot_options::kDefined) {
      return false;
    }
    FLASH->CR |= FLASH_CR_OPTSTRT;
    __DSB();
    return flash_idle() && !(FLASH->SR & kErrors);
  }

  // Only the first of the six words: the manual does not say how the reserved
  // bits of the others are complemented, and a false alarm would block the launch.
  // The option bytes are not cached (RM0440 5.3.4).
  bool stored(uint32_t want)
  {
    const volatile uint32_t *user = reinterpret_cast<const volatile uint32_t *>(kUserOptions);
    return boot_options::stored_ok(user[0], user[1], want);
  }

  void launch()
  {
    FLASH->CR |= FLASH_CR_OBL_LAUNCH;
    __DSB();
    wait_ms(100);
  }
};

void startup()
{
  // A DFU upload starts the application without a reset, so an interrupt may
  // still be pending. SystemInit has already put the clock back to HSI16.
  __disable_irq();
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

  // First: stop D10 high from pulling D12 to ground through 5.1k.
  RCC->APB1ENR1 |= RCC_APB1ENR1_PWREN;
  (void)RCC->APB1ENR1;
  PWR->CR3 |= PWR_CR3_UCPD_DBDIS;

  Chip chip;
  can_boot_status = boot_options::run(chip);
  FLASH->CR |= FLASH_CR_LOCK;  // also sets OPTLOCK
  __enable_irq();
}

// The C library calls this list before any constructor.
__attribute__((section(".preinit_array"), used)) void (*const startup_entry)() = startup;

}  // namespace

#endif
