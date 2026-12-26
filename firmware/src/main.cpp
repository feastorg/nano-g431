// Bring-up test for the nano-g431. Not yet run on a board.
//
// Send commands on the USB serial port, one per line; ? lists them. No header
// pin is driven until asked for, except D13, which blinks its LED. D13 is also
// a TIM8 low side, and D2 or D9 may be a gate driver's enable, so test the
// board off its carrier: pins are refused until "bare" confirms that.
#include <Arduino.h>
#include <Wire.h>

#include "can_boot.h"

namespace {

struct Pin {
  const char *name;
  uint32_t number;
};
const Pin kPins[] = {
    {"D0", 0},   {"D1", 1},   {"D2", 2},   {"D3", 3},   {"D4", 4},   {"D5", 5},
    {"D6", 6},   {"D7", 7},   {"D8", 8},   {"D9", 9},   {"D10", 10}, {"D11", 11},
    {"D12", 12}, {"D13", 13}, {"A0", A0},  {"A1", A1},  {"A2", A2},  {"A3", A3},
    {"A4", A4},  {"A5", A5},  {"A6", A6},  {"A7", A7},
};

const Pin *driven = nullptr;
bool bare = false;
uint32_t counter = 0;

void release_pin()
{
  if (driven) {
    pinMode(driven->number, driven->number == LED_BUILTIN ? OUTPUT : INPUT_ANALOG);
    driven = nullptr;
  }
}

void drive(const String &line)
{
  const int space = line.indexOf(' ');
  const String name = line.substring(0, space);
  const String level = line.substring(space + 1);
  const Pin *pin = nullptr;
  for (const Pin &p : kPins) {
    if (name.equalsIgnoreCase(p.name)) {
      pin = &p;
    }
  }
  if (!pin || space < 0 || (level != "0" && level != "1")) {
    Serial.println("unknown command; ? for help");
    return;
  }
  if (!bare) {
    Serial.println("refused: D3, D6, D10 and others switch motor gates on a carrier."
                   " Take the board off it, then send: bare");
    return;
  }
#ifdef NANO_G431_CAN_BOOT
  if (pin->number == PB8) {
    Serial.println("refused: with CAN fitted, the transceiver drives D4");
    return;
  }
#endif
  release_pin();
  driven = pin;
  digitalWrite(pin->number, level == "1");
  pinMode(pin->number, OUTPUT);
  Serial.printf("%s %s\n", pin->name, level == "1" ? "high" : "low");
}

void scan_i2c()
{
  release_pin();
  // Without pull-ups every address would time out.
  pinMode(SDA, INPUT_PULLDOWN);
  pinMode(SCL, INPUT_PULLDOWN);
  delay(1);
  const bool pulled_up = digitalRead(SDA) && digitalRead(SCL);
  pinMode(SDA, INPUT_ANALOG);
  pinMode(SCL, INPUT_ANALOG);
  if (!pulled_up) {
    Serial.println("i2c: A4 or A5 is low: no pull-up to 3.3 V, or the bus is held");
    return;
  }
  Wire.begin();
  int found = 0;
  for (uint8_t address = 0x08; address < 0x78; address++) {
    Wire.beginTransmission(address);
    if (Wire.endTransmission() == 0) {
      Serial.printf("i2c: 0x%02X\n", address);
      found++;
    }
  }
  Wire.end();
  pinMode(SDA, INPUT_ANALOG);
  pinMode(SCL, INPUT_ANALOG);
  Serial.printf("i2c: %d found\n", found);
}

// One 64-byte CAN-FD frame, 1 Mbit/s then 2 Mbit/s, inside the chip. D4 and D5
// are not connected to the peripheral, so this proves the clock and the
// peripheral, not the pins.
const char *can_loopback()
{
  __HAL_RCC_FDCAN_CLK_ENABLE();
  FDCAN_HandleTypeDef can = {};
  can.Instance = FDCAN1;
  can.Init.ClockDivider = FDCAN_CLOCK_DIV1;
  can.Init.FrameFormat = FDCAN_FRAME_FD_BRS;
  can.Init.Mode = FDCAN_MODE_INTERNAL_LOOPBACK;
  can.Init.NominalPrescaler = 10;  // 170 MHz / 10 / 17
  can.Init.NominalSyncJumpWidth = 4;
  can.Init.NominalTimeSeg1 = 12;
  can.Init.NominalTimeSeg2 = 4;
  can.Init.DataPrescaler = 5;  // 170 MHz / 5 / 17
  can.Init.DataSyncJumpWidth = 4;
  can.Init.DataTimeSeg1 = 12;
  can.Init.DataTimeSeg2 = 4;
  can.Init.TxFifoQueueMode = FDCAN_TX_FIFO_OPERATION;

  FDCAN_TxHeaderTypeDef tx = {};
  tx.Identifier = 0x123;
  tx.IdType = FDCAN_STANDARD_ID;
  tx.TxFrameType = FDCAN_DATA_FRAME;
  tx.DataLength = FDCAN_DLC_BYTES_64;
  tx.BitRateSwitch = FDCAN_BRS_ON;
  tx.FDFormat = FDCAN_FD_CAN;
  uint8_t sent[64];
  uint8_t received[64] = {};
  for (int i = 0; i < 64; i++) {
    sent[i] = i * 7 + counter;
  }

  // Frames that match no filter go to FIFO 0, the reset setting.
  const char *result = "failed: setup";
  if (HAL_FDCAN_Init(&can) == HAL_OK && HAL_FDCAN_Start(&can) == HAL_OK &&
      HAL_FDCAN_AddMessageToTxFifoQ(&can, &tx, sent) == HAL_OK) {
    result = "failed: nothing received";
    const uint32_t start = millis();
    while (millis() - start < 10) {
      if (HAL_FDCAN_GetRxFifoFillLevel(&can, FDCAN_RX_FIFO0)) {
        FDCAN_RxHeaderTypeDef rx = {};
        const bool ok = HAL_FDCAN_GetRxMessage(&can, FDCAN_RX_FIFO0, &rx, received) == HAL_OK &&
                        rx.Identifier == tx.Identifier && rx.DataLength == tx.DataLength &&
                        rx.BitRateSwitch == FDCAN_BRS_ON && memcmp(sent, received, sizeof(sent)) == 0;
        result = ok ? "ok" : "failed: wrong frame";
        break;
      }
    }
  }
  HAL_FDCAN_Stop(&can);
  __HAL_RCC_FDCAN_FORCE_RESET();
  __HAL_RCC_FDCAN_RELEASE_RESET();
  __HAL_RCC_FDCAN_CLK_DISABLE();
  return result;
}

void show_options()
{
  static const char *const kStatus[] = {"not built in", "nothing to change", "REFUSED",
                                        "PROGRAM FAILED", "VERIFY FAILED: keep power on, use SWD",
                                        "LAUNCH FAILED"};
  const uint32_t optr = FLASH->OPTR;
  Serial.printf("OPTR 0x%08lX: RDP 0x%02lX nSWBOOT0 %d nBOOT0 %d nBOOT1 %d\n", optr, optr & 0xFF,
                !!(optr & FLASH_OPTR_nSWBOOT0), !!(optr & FLASH_OPTR_nBOOT0),
                !!(optr & FLASH_OPTR_nBOOT1));
  Serial.printf("PCROP1SR 0x%08lX PCROP1ER 0x%08lX WRP1AR 0x%08lX WRP1BR 0x%08lX SEC1R 0x%08lX\n",
                FLASH->PCROP1SR, FLASH->PCROP1ER, FLASH->WRP1AR, FLASH->WRP1BR, FLASH->SEC1R);
  Serial.printf("OPTVERR %d, startup code: %s\n", !!(FLASH->SR & FLASH_SR_OPTVERR),
                kStatus[static_cast<int>(can_boot_status)]);
}

void banner()
{
  const bool crystal = __HAL_RCC_GET_PLL_OSCSOURCE() == RCC_PLLSOURCE_HSE;
  Serial.printf("nano-g431 bring-up, %lu MHz from %s\n", SystemCoreClock / 1000000,
                crystal ? "the crystal" : "HSI16: THE CRYSTAL DID NOT START");
  Serial.println("?         this text\n"
                 "o         option bytes\n"
                 "b         BOOT button\n"
                 "i         scan I2C on A4/A5\n"
                 "c         CAN-FD loopback inside the chip\n"
                 "bare      confirm the board is off its carrier, to allow:\n"
                 "D3 1      drive one pin high (0 for low); the last one is released\n"
                 "z         release the pin");
}

void run(const String &line)
{
  if (line == "?") {
    banner();
  } else if (line == "o") {
    show_options();
  } else if (line == "b") {
    Serial.println(digitalRead(USER_BTN) ? "BOOT pressed" : "BOOT up");
  } else if (line == "i") {
    scan_i2c();
  } else if (line == "c") {
    Serial.printf("can: %s\n", can_loopback());
  } else if (line == "bare") {
    bare = true;
    Serial.println("pins allowed");
  } else if (line == "z") {
    release_pin();
    Serial.println("released");
  } else if (line.length()) {
    drive(line);
  }
}

}  // namespace

void setup()
{
  // The JTAG pull-ups on A5 and D12 are on from reset until this.
  pinMode(A5, INPUT_ANALOG);
  pinMode(12, INPUT_ANALOG);
  pinMode(USER_BTN, INPUT_PULLDOWN);
  pinMode(LED_BUILTIN, OUTPUT);
  Serial.begin(115200);
}

void loop()
{
  static bool connected = false;
  if (Serial && !connected) {
    banner();
    show_options();
  }
  connected = Serial;

  static uint32_t last = 0;
  if (millis() - last >= 500) {
    last = millis();
    if (!driven || driven->number != LED_BUILTIN) {
      digitalToggle(LED_BUILTIN);
    }
    if (++counter % 10 == 0 && connected) {
      Serial.printf("up %lu s\n", counter / 2);
    }
  }

  static String line;
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\r' || c == '\n') {
      run(line);
      line = "";
    } else if (line.length() < 16) {
      line += c;
    }
  }
}
