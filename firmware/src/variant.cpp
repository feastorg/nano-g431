// Pin table and clock setup for the nano-g431. Not yet run on a board.
#include "pins_arduino.h"

const PinName digitalPin[] = {
    PC_11,  // D0 / RX
    PC_10,  // D1 / TX
    PB_11,  // D2
    PA_8,   // D3
    PB_8,   // D4 / CAN RX
    PB_9,   // D5 / CAN TX
    PA_9,   // D6
    PB_12,  // D7
    PB_15,  // D8
    PC_6,   // D9
    PA_10,  // D10 / SS
    PB_5,   // D11 / MOSI
    PB_4,   // D12 / MISO
    PB_3,   // D13 / SCK, LED
    PA_4,   // A0
    PA_1,   // A1
    PA_3,   // A2
    PA_0,   // A3
    PB_7,   // A4 / SDA
    PA_15,  // A5 / SCL
    PA_7,   // A6
    PB_0,   // A7
    PC_13,  // BOOT button
};
static_assert(sizeof(digitalPin) / sizeof(digitalPin[0]) == NUM_DIGITAL_PINS, "pin count");

const uint32_t analogInputPin[] = {14, 15, 16, 17, 18, 19, 20, 21};

// 170 MHz from the 12 MHz crystal: 12 / 3 * 85 / 2. USB runs from HSI48, which
// needs the CRS to stay within USB's tolerance; the stock clock setup leaves
// the CRS off. If the crystal does not start, run from HSI16 (16 / 4 * 85 / 2)
// so that USB still works and the test program can say so.
extern "C" void SystemClock_Config(void)
{
  // After a DFU upload the ROM jumps to the application without a reset, and may
  // leave the PLL running. Not done otherwise: it clears the reset flags.
  if (__HAL_RCC_GET_SYSCLK_SOURCE() != RCC_SYSCLKSOURCE_STATUS_HSI) {
    HAL_RCC_DeInit();
  }
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1_BOOST);

  RCC_OscInitTypeDef osc = {};
  osc.OscillatorType = RCC_OSCILLATORTYPE_HSE | RCC_OSCILLATORTYPE_HSI | RCC_OSCILLATORTYPE_HSI48;
  osc.HSEState = RCC_HSE_ON;
  osc.HSIState = RCC_HSI_ON;
  osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  osc.HSI48State = RCC_HSI48_ON;
  osc.PLL.PLLState = RCC_PLL_ON;
  osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  osc.PLL.PLLM = RCC_PLLM_DIV3;
  osc.PLL.PLLN = 85;
  osc.PLL.PLLP = RCC_PLLP_DIV2;
  osc.PLL.PLLQ = RCC_PLLQ_DIV2;
  osc.PLL.PLLR = RCC_PLLR_DIV2;
  if (HAL_RCC_OscConfig(&osc) != HAL_OK) {
    osc.HSEState = RCC_HSE_OFF;
    osc.PLL.PLLSource = RCC_PLLSOURCE_HSI;
    osc.PLL.PLLM = RCC_PLLM_DIV4;
    if (HAL_RCC_OscConfig(&osc) != HAL_OK) {
      Error_Handler();
    }
  }

  RCC_ClkInitTypeDef clk = {};
  clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
  clk.APB1CLKDivider = RCC_HCLK_DIV1;
  clk.APB2CLKDivider = RCC_HCLK_DIV1;
  if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_4) != HAL_OK) {
    Error_Handler();
  }

  RCC_PeriphCLKInitTypeDef periph = {};
  periph.PeriphClockSelection = RCC_PERIPHCLK_USB | RCC_PERIPHCLK_FDCAN;
  periph.UsbClockSelection = RCC_USBCLKSOURCE_HSI48;
  periph.FdcanClockSelection = RCC_FDCANCLKSOURCE_PCLK1;
  if (HAL_RCCEx_PeriphCLKConfig(&periph) != HAL_OK) {
    Error_Handler();
  }

  __HAL_RCC_CRS_CLK_ENABLE();
  RCC_CRSInitTypeDef crs = {};
  crs.Prescaler = RCC_CRS_SYNC_DIV1;
  crs.Source = RCC_CRS_SYNC_SOURCE_USB;
  crs.Polarity = RCC_CRS_SYNC_POLARITY_RISING;
  crs.ReloadValue = __HAL_RCC_CRS_RELOADVALUE_CALCULATE(48000000, 1000);
  crs.ErrorLimitValue = RCC_CRS_ERRORLIMIT_DEFAULT;
  crs.HSI48CalibrationValue = RCC_CRS_HSI48CALIBRATION_DEFAULT;
  HAL_RCCEx_CRSConfig(&crs);
}
