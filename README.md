# nano-g431

A Nano-format STM32G431CBU6 development board: Cortex-M4F at 170 MHz, 128 KB flash, 32 KB RAM, three
op-amps, USB-C on the chip's own USB, CAN-FD on the header, TPS54202 buck from VIN, the classic Nano pinout.
43.18 × 17.78 mm, four layers, parts on both sides. It is meant for motor control.

**This is a 3.3 V board.** A0 to A3, A6, A7, RESET, A5 and D12 take 3.3 V at most. The other pins take 5 V
only while the board is powered. Read [5 V signals](#5-v-signals) before plugging it into a 5 V carrier.

**Board:** KiCad project in [`hardware/`](hardware/) · details in [`grain.yaml`](grain.yaml)

## Status

- Revision: r1, routed, not ordered. ERC has no findings. DRC with schematic parity has no errors and no
  unconnected items, with 8 warnings: 7 for J1's, J2's and J3's silkscreen at the board edge, and 1 for U1's
  footprint, edited on purpose (see [Layout](#layout)). The longest source stamp gives the same result.
- [`firmware/`](firmware/) builds, with a bring-up test and the startup code for CAN, but nothing has run on a board. The
  boot sequence below comes from the manuals and is untested.

## Pin map

Checked against DS12589 Rev 6, tables 12 and 13.

| Nano pin | Port | U1 pin | Function | Timer | 5 V while powered |
| --- | --- | --- | --- | --- | --- |
| D0 / RX | PC11 | 40 | USART3 RX | TIM8_CH2N | yes |
| D1 / TX | PC10 | 39 | USART3 TX | TIM8_CH1N | yes |
| D2 | PB11 | 24 | ADC12_IN14 | TIM2_CH4 | yes |
| D3 | PA8 | 30 | | **TIM1_CH1** | yes |
| D4 | PB8 | 46 | FDCAN1 RX, BOOT0 | TIM8_CH2, TIM4_CH3 | yes |
| D5 | PB9 | 47 | FDCAN1 TX | TIM8_CH3, TIM4_CH4 | yes |
| D6 | PA9 | 31 | | **TIM1_CH2** | yes |
| D7 | PB12 | 25 | TIM1 break input, ADC1_IN11 | no PWM | yes |
| D8 | PB15 | 28 | ADC2_IN15 | TIM1_CH3N, TIM15_CH2 | yes |
| D9 | PC6 | 29 | | TIM8_CH1, TIM3_CH1 | yes |
| D10 / SS | PA10 | 32 | chip select, by software | **TIM1_CH3** | yes |
| D11 / MOSI | PB5 | 43 | SPI1 MOSI | TIM8_CH3N, TIM3_CH2 | yes |
| D12 / MISO | PB4 | 42 | SPI1 MISO | TIM8_CH2N, TIM3_CH1 | **no** |
| D13 / SCK, LED L | PB3 | 41 | SPI1 SCK | TIM8_CH1N, TIM2_CH2 | yes |
| A0 | PA4 | 12 | ADC2_IN17, **DAC1_OUT1** | TIM3_CH2 | **no** |
| A1 | PA1 | 9 | ADC12_IN2, OPAMP1 and 3 VINP, COMP1 INP | TIM2_CH2 | **no** |
| A2 | PA3 | 11 | ADC1_IN4, OPAMP1 VINP, COMP2 INP | TIM2_CH4 | **no** |
| A3 | PA0 | 8 | ADC12_IN1 | TIM2_CH1 | **no** |
| A4 / SDA | PB7 | 45 | I2C1 SDA | TIM4_CH2 | yes |
| A5 / SCL | PA15 | 38 | I2C1 SCL | TIM2_CH1 | **no** |
| A6 | PA7 | 15 | ADC2_IN4, OPAMP1 and 2 VINP, COMP2 INP | TIM1_CH1N | **no** |
| A7 | PB0 | 17 | ADC1_IN15, OPAMP2 and 3 VINP, COMP4 INP | TIM1_CH2N | **no** |
| RESET (both) | PG10 | 7 | NRST, active low | | **no** |
| AREF | | | 3.3 V output, see [AREF](#aref) | | tolerated |

- D3, D5, D6, D9 and D10 use five different channels: TIM1_CH1, TIM8_CH3 or TIM4_CH4, TIM1_CH2, TIM8_CH1,
  TIM1_CH3. So D3, D6 and D10 are the three phases of one advanced timer.
- Six-step or FOC with hardware dead time: D3, D6, D10 high side, A6, A7, D8 low side, D7 the fault input. CAN
  (D4, D5), SPI and I2C stay free, and A1 (OPAMP3) and A2 (OPAMP1) sense two phases.
- With a gate driver that takes three PWMs, three shunts go to A1 (OPAMP1), A6 (OPAMP2) and A7 (OPAMP3), each also on
  a comparator that can trip TIM1. The op-amps reach the ADCs inside the chip and use its internal gain.
- A second bridge on TIM8, if SPI and CAN are not used: D9, D4, D5 and D13, D12, D11.
- PC13 reads the BOOT button. PA2, PA5, PA6, PB1, PB2, PB6, PB10, PB13, PB14, PC4, PC14 and PC15 are not
  brought out.

### As a Slice Interface 2 module

Against the draft's Nano site (MCU-1): I2C1 on A4/A5, SLOT_ID on A3 (ADC), BUS_EN on D2, WS2812 on D9 (TIM8_CH1,
which has DMA). TIM1 stays on D3, D6 and D10, so three-phase PWM needs a slice without SYNC (D3) and INT_N (D6). The
draft leaves D4 and D5 unconnected, so CAN is not available there. Pull SLOT_ID up to the 3V3 pin, not AREF.

## 5 V signals

DS12589 tables 14 and 17. The board adds no level shifting or clamps.

| Pins | Powered | Board off (VDD = 0) |
| --- | --- | --- |
| FT: D0 to D11, D13, A4, A5 | 5.5 V | 3.6 V, absolute maximum 4.0 V |
| FT_c: D12 | 5.0 V, absolute maximum 5.5 V | the same |
| TT: A0 to A3, A6, A7 | VDD + 0.3 V, absolute maximum 4.0 V | 0.3 V, absolute maximum 4.0 V |
| NRST: RESET | 3.3 V, absolute maximum 4.0 V | absolute maximum 4.0 V |

- Above VDD + 0.3 V a pin's internal pull-up and pull-down must be off. After reset the chip turns on pull-ups on
  PA15 (A5) and PB4 (D12), its JTAG pins, until firmware sets the pins up. So a 5 V pull-up on SCL is out of
  specification at every reset. **Pull the I2C bus up to 3.3 V.**
- The board off with 5 V still on a pin is over the maximum for every pin but D12.
- 3.3 V on an FT pin with the board off is inside the limits, so an I2C bus at 3.3 V may stay powered.

## Boot and programming

USB-C goes to the chip's own USB (full speed), with ST's DFU bootloader in ROM. SWD is on three pads on top: `CLK`,
`DIO` and `GND`. Centres in mm from the board's top-left corner (the USB end, J2 along the top): (11.1, 6.05),
(11.1, 4.05) and (11.08, 12.7).

D4 is PB8, which is also BOOT0. The option bytes decide who picks the boot memory (RM0440 table 5):

| nSWBOOT0 | nBOOT0 | Boots |
| --- | --- | --- |
| 1 | any | from the pin: PB8 low the application, high the bootloader |
| 0 | 1 | the application, whatever PB8 does |

The table holds with nBOOT1 at 1 and BOOT_LOCK at 0, as they leave the factory: with nBOOT1 at 0, "the bootloader" becomes
SRAM. The factory value is 0xFFEFF8AA: both bits are 1, so **a new chip follows the pin**. An idle CAN transceiver holds
D4 high, and the board would start the bootloader at every reset until nSWBOOT0 is cleared. The chip has no check for
empty flash: with nSWBOOT0 at 0 and blank flash it does not reach the bootloader.

**First time:**

1. Take the board off its carrier. Connect USB. Hold BOOT (SW2), press and release RESET (SW1), release BOOT.
   It appears as a DFU device.
2. Flash the application.
3. Only for a board that will have CAN, or any pull-up, on D4: nSWBOOT0 must be 0 and nBOOT0 1. An application with the
   startup code below does that itself. Without it: `STM32_Programmer_CLI -c port=USB1 -ob nSWBOOT0=0 nBOOT0=1`.

**Later:**

- nSWBOOT0 still 1: BOOT and RESET, as above.
- nSWBOOT0 at 0: the chip no longer looks at the button, so the firmware must. BOOT also drives PC13 high.
  The startup code, [`can_boot.cpp`](firmware/src/can_boot.cpp), reads PC13 with a pull-down, before the clock setup and
  before anything in the sketch can crash:
  - **Held for 20 ms:** it sets nSWBOOT0 to 1 and launches the option bytes (OBL_LAUNCH). The chip resets, reads BOOT0
    high from the button, and starts DFU. Setting the option back first, rather than jumping to the ROM, means an
    interrupted download can be retried with the button. **Press RESET once and keep holding BOOT for a second after
    it**: the write comes first, and a second RESET during it is the case below.
  - **Not held:** it makes nSWBOOT0 0 and nBOOT0 1, if they are not already, and launches them. Both matter: with both at
    0 the chip always starts the bootloader.
  - It writes nothing if the bits are right, and refuses if the option bytes failed to load, RDP is not level 0, nBOOT1
    is 0 or BOOT_LOCK is 1.
- With CAN connected, the start after a download does not come from RESET: D4 is high, so RESET returns to the bootloader.
  `pio run -t upload` ends with DFU's start command, which runs the application. Otherwise finish with
  `-ob nSWBOOT0=0 nBOOT0=1`, or take the board off the carrier first.
- On a live CAN bus the transceiver can hold D4 low against the button's 1k. Then the application starts instead of the
  bootloader: disconnect the bus and try again.
- **Without that code, or with an application that breaks it, a board with nSWBOOT0 at 0 is reachable only over SWD.**

**Do not remove power or press RESET while option bytes are being written**, by the startup code or by a programmer. A reset
is as bad as a power cut (RM0440 5.3.5). The chip erases both option pages and then programs them, 50 ms at most (DS12589:
24.5 ms to erase a page). At the next power-up each option word that did not get written loads as a default (RM0440 5.4.2):

- **No word written:** nSWBOOT0 1, read protection level 1, all flash under PCROP. The application is lost. BOOT and RESET
  should reach the bootloader.
- **Only the first word written:** nSWBOOT0 as intended and no read protection, but the PCROP word is bad, so all flash may
  be under PCROP. The application cannot run. If nSWBOOT0 was being cleared, the button does nothing either and **SWD is
  the only way in**. The manual does not give the order of the words, so this may or may not happen.

Either way SWD should recover the chip, by erasing it: PCROP goes only when read protection drops from level 1 to level 0
with PCROP_RDP at 1. From level 0, set RDP to level 1 first (`-ob RDP=0xBB`) and remove power once, then
`-ob PCROP_RDP=1 RDP=0xAA`. `-rdu` alone does nothing at level 0. I have not tried any of this. The startup code writes
once when an application first starts and twice for each update with the button, never at a normal start. A cut before or
after the write is harmless.

The button reaches PB8 through D5 (diode) and R15 (1k). R18 (220k) holds PB8 low, weakly enough that D4 works with an
internal pull-up. D5 keeps D4 from driving PC13.

### Motor carriers: the bootloader can start by itself

While nSWBOOT0 is 1 and D4 is high, every reset and every power-up enters the bootloader. An idle CAN transceiver
holds D4 high, so this happens on a new board, and again after an interrupted update. The bootloader drives D1 and D6
high as UART outputs, and pulls up D0, D3, D10 and A2 (AN2606 table 116). D6 is a TIM1 phase: **one high side can stay
on with no firmware running.** So:

- The gate driver's enable must be pulled low on the carrier, and driven from D9 (PC6) or D2 (PB11), which the
  bootloader leaves alone. A driver that is always enabled is not safe with this board.
- Do not apply motor power until nSWBOOT0 has been cleared and read back. The bring-up test prints it (`o`).
- Remove motor power before an update.
- D12 (PB4) has a 25 to 55 kΩ pull-up from reset. If it drives a low side (TIM8_CH2N), give that gate a pull-down
  strong enough to win.

## Firmware

[`firmware/`](firmware/) is a PlatformIO project with a bring-up test. **None of it has run on a board.**

    cd firmware
    pio run              # build
    pio test -e native   # test the startup logic on the PC

| Environment | Upload | Startup code for CAN |
| --- | --- | --- |
| `nano_g431` | USB | no |
| `nano_g431_swd` | ST-Link | no |
| `nano_g431_can` | USB | **yes, writes option bytes** |
| `nano_g431_can_swd` | ST-Link | **yes, writes option bytes** |

- Every upload over USB, the first included: hold BOOT, press and release RESET once, count to one, release BOOT, then
  `pio run -e nano_g431 -t upload`. USB serial cannot start the bootloader.
- It uses PlatformIO's stock STM32G431CB board. [`variant_nano_g431.h`](firmware/include/variant_nano_g431.h) and
  [`variant.cpp`](firmware/src/variant.cpp) number the pins as on the silkscreen, because the stock numbers are the chip's
  ports: there `digitalWrite(3, HIGH)` drives A2. They also run the chip from the crystal and turn on the CRS, which the
  stock clock setup leaves off. A sketch needs both files.
- `Serial` is USB, `Serial3` is D0 and D1, `Wire` is A4 and A5, `SPI` is D10 to D13.
- For CAN, also copy `can_boot.cpp`, `can_boot.h` and `boot_options.h`, and build with `-D NANO_G431_CAN_BOOT`.

The test blinks LED L and prints a counter on USB serial. Type `?` in `pio device monitor` for its commands: read the
option bytes, scan I2C, send a CAN-FD frame to itself inside the chip, and drive one header pin at a time. Until asked it
drives only D13, the LED. **Run it off the carrier:** D13 is a TIM8 low side, and the pin commands could switch a gate.
They are refused until `bare` confirms it.

### First bench test

In this order, so that a mistake can be undone over SWD. No carrier and no motor power until step 8.

1. Wire an ST-Link to the SWD pads and RESET. Run `STM32_Programmer_CLI -c port=SWD mode=UR -ob displ` and keep the output.
   Do not go on until this works every time.
2. Flash `nano_g431_swd`. Check that it says 170 MHz from the crystal, then `o`, `c` and the pins. `o` must show OPTVERR 0:
   if it shows 1 on a new chip, the startup code will refuse to write.
3. Upload `nano_g431` over USB, and check that it starts by itself afterwards.
4. Over SWD, write `-ob nSWBOOT0=0 nBOOT0=1`, reset, read it back, and write `nSWBOOT0=1` again. That tries the option write
   without my code.
5. Flash `nano_g431_can_swd`, and touch neither power nor RESET for a few seconds. `o` must show nSWBOOT0 0 and nBOOT0 1.
   Run `-ob displ` again and compare RDP, BOR, the PCROP and WRP start and end, PCROP_RDP and BOOT_LOCK with step 1 by name:
   reserved bits in the raw words may turn to 1 at the first write (RM0440 5.4.1). Then reset ten times, a second or more
   apart: it must say "nothing to change" each time.
6. Hold BOOT, press RESET once and hold on for a second. DFU must appear, and
   `pio run -e nano_g431_can -t upload` must end in the running application with nSWBOOT0 at 0.
7. Fit 10k from D4 to 3V3, in place of a transceiver, and repeat the ten resets and step 6. Then try the case of a new
   chip: write `-ob nSWBOOT0=1` over SWD and reset. DFU must appear without the button, and the same upload must end in
   the running application with nSWBOOT0 at 0.
8. Only then use a carrier: first with CAN, then with motor power, by the rules above.

Cutting power or pressing RESET during the write is a test for a chip I can afford to lose.

## Chip notes

- **JTAG pins.** A5 and D12 have a pull-up of about 40k from reset until firmware sets them up. D13 floats. That
  does no harm to an I2C bus at 3.3 V or an SPI bus.
- **USB-PD pull-downs.** After reset, a high level on D10 (PA10) puts 5.1k from D12 (PB4) to ground, and D6 (PA9) does
  the same to PB6, which is not connected. Firmware should set UCPD1_DBDIS in PWR_CR3 first thing. The Arduino core does,
  and so does the startup code.
- **Clocks.** USB runs from HSI48, trimmed by USB itself (CRS), which firmware must turn on: HSI48 alone can be 3 %
  off. The 12 MHz crystal is for CAN: HSI16 is -0.75/+0.5 % at 30 °C, and moves another ±1 % from 0 to 85 °C. CAN
  allows 1.58 % at best, at 125 kbit/s or less, and CAN-FD less. 12 MHz / 3 × 85 / 2 gives 170 MHz, which divides to
  1, 2 and 5 Mbit/s exactly.
- Y1 has no series resistor. With 50 Ω ESR and C0 taken as 3 pF its critical gm is 0.19 mA/V
  against the 1.5 mA/V limit; 1k in series would make it 4. Its drive level is at most 155 µW with 50 Ω, a
  full 3.3 V swing on HSE_IN and 20 pF on each side (AN2867 3.5.2), against Abracon's 200 µW maximum. If the 50 Ω
  is the crystal's motional resistance, that bound is 262 µW. No resistor that the gm limit allows (340 Ω) brings that
  under 200, but 12 pF for C35 and C36 would bring it to 189 µW. Measure the swing on HSE_IN on the first board:
  up to 2.8 V peak to peak is safe either way.

### AREF

VREF+ is tied to VDDA on the board. The AREF pin shows it through R10 (10k), so it is an output for sensing, not an
input. A capacitor there is harmless, and 5 V there pushes 0.17 mA into the 3.3 V rail. **Never enable VREFBUF, and
never clear HIZ in VREFBUF_CSR:** either would drive VREF+ against the supply.

## Power

VIN, USB and the 5 V rail are nano-2354b's, same circuit and values.

- VIN 7 to 18 V: U3 (TPS54202H) makes +5V. D4 (SMAJ18A) clamps hot-plug ringing. There is no reverse-polarity
  protection.
- **Plugging in a live supply:** up to 18 V. With about 1 m of cable, the ringing on the ceramic input caps peaks near 19 V
  from 12 V and 28 V from 18 V (my estimate, not measured), against U3's 30 V absolute maximum (TI SLVSDG7A 6.1).
- USB: VBUS through F1 (500 mA PTC) and D2 (Schottky) to +5V.
- The 5V header pin is the +5V rail: an output on USB or VIN, and a carrier can feed it instead.
  Then U3's high-side body diode puts about 4 V on the VIN pin: anything the carrier hangs on VIN draws through it.
- U4 (AP2112K-3.3) makes +3.3V for the chip and the 3V3 pin. Plan on about 250 mA in total: a rise of about 78 °C at
  184 °C/W with no copper, so less than that above a 45 °C ambient.
- VDDA is +3.3V through FB1.

## Current sensing

- The comparators' input offset is -20 to +3 mV (ES0431 2.6.1). That is large against a shunt voltage: amplify first.
- A2 (PA3) is also OPAMP1's inverting input. Fast edges there disturb the amplifier's gain mode (ES0431 2.7.1), so keep
  A2 quiet when OPAMP1 is in use.

## Layout

- Four layers: F signals and a GND pour, In1 solid GND with no tracks, In2 +3.3V, +5V, VIN and GND pours, B signals
  with +5V, VIN, VUSB, +3.3V and GND pours. Tracks and clearances are 0.15 mm or more; all 139 vias are 0.5 mm with a
  0.3 mm hole, 0.15 mm or more from any pad that takes paste.
- The pours join SMD pads solid and through-hole pads through thermal reliefs, so the headers hand-solder.
- U1 is turned so that its USB pins are at the USB end and its analog pins face the analog header. Its ground pad has 9
  vias in a cross. Its paste is four 2.2 mm windows instead of KiCad's sixteen, so that no via is in paste. Keep the edit
  when updating footprints.
- In2 also carries the USB pair, D8, SDA, SCL, AREF and a 3 mm hop of D13. None of them splits a supply pour.
- +5V goes from D2 to U4 on B, through three vias into a band on In2 along the analog header, and to L1 and
  the 5V pin. It is 0.5 mm at its narrowest, at U4. The buck's own output joins L1 to C13 to C15 through five vias.
- +3.3V leaves U4 through three vias into In2. Pins 23 and 35 each have their own via beside them; pins 1 and 48 are fed
  on F from U4's vias. The 3V3 pin has its own 0.6 mm run on B.
- VDDA: FB1, C33, C32 and R10 are on B under C34 and C31. One via, between U1 and those two, feeds pins 20 and 21.
- C23, C25, C31 and C34 are beside their pins on U1's side. C24 (pin 35), C26 (VBAT) and C22 are on B.
- USB: U2 (ESD) is under J1's contacts. The pair runs together on In2 from U2 to pins 33 and 34, with In1's GND unbroken
  over it. 20 mm for D+ and 24 mm for D-; at 12 Mbit/s the difference does not matter.
- Crystal: HSE_IN is 3 mm and HSE_OUT 8 mm, which passes under C35 and between Y1's pads. GND is poured round both, and
  no signal runs under Y1.
- A1, A2, A6 and A7 stay 4.5 mm or more from D3, D6 and D10 and 8 mm from the buck's SW. VDDA stays 3.1 and 12 mm away.
- Buck (TI SLVSDG7A section 10): nano-2354b's placement and copper. U3 and its input caps on B, L1 on F over U3's edge,
  SW through two vias.

## Bill of materials

The schematic is the BOM. Each fitted part carries `Manufacturer`, `MPN` and `LCSC`: a JLC part number, or `hand` for
the two pin headers. `just bom` writes `build/bom.csv`. JLC parts sit on both sides: a two-sided Standard assembly.

## Before ordering

- [ ] Pre-fab checklist in bread-infra's
      [jlc-ordering.md](https://github.com/feastorg/bread-infra/blob/main/docs/jlc-ordering.md#pre-fab-checklist).
- [x] JLC placement rows in bread-infra (v1.21.14): U1 at 270 degrees with pin 1 confirmed, the other new parts at 0.
- [ ] In JLC's placement preview, check D2 first, then D1 and D3. JLC's symbol for D2 calls the large pad the anode, and
      its silkscreen marks the small one. Vishay's drawing (88915) has the cathode band at the large terminal, which is
      our +5V pad. The LEDs' pads are numbered the other way round, but JLC's cathode mark lands on our cathode.
- [x] The startup code for boards with CAN on D4 is written, but untested: see [Firmware](#firmware).

## References

- [DS12589](https://www.st.com/resource/en/datasheet/stm32g431cb.pdf), STM32G431 datasheet, Rev 6
- RM0440 Rev 9, reference manual · AN2606 Rev 71, bootloader · AN5093 Rev 2, hardware · ES0431 Rev 10, errata

## License

Hardware under CERN-OHL-S-2.0, software under GPL-3.0-or-later: see [LICENSING.md](LICENSING.md).
