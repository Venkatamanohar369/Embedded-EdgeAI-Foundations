# Electrical Components Reference & Hardware Troubleshooting Guide

A practical bench engineering reference for passive and active component selection, sizing calculations, power rail bring-up, Digital Multimeter (DMM) diagnostics, and logic analyzer / oscilloscope debugging before flashing firmware.

---

## 1. Passive & Active Component Reference

### 1.1 Resistors
- **Primary Roles:** Current limiting (LEDs, base/gate drive), pull-up/pull-down bias, voltage dividers, I2C open-drain termination, shunt current sensing, SPI series damping ($22\,\Omega\text{--}47\,\Omega$).
- **Key Sizing Equations:**
  - Power dissipation: $P = I^2 R = \frac{V^2}{R}$. Always derate by at least $2\times$ (e.g., use a $0.25\,\text{W}$ resistor if calculated dissipation exceeds $0.125\,\text{W}$).
  - LED current limit: $R_{\text{LED}} = \frac{V_{\text{CC}} - V_F}{I_F}$ (typical GPIO indicator: $V_{\text{CC}} = 3.3\,\text{V}$, $V_F \approx 2.0\,\text{V}$, $I_F = 4\,\text{mA} \Rightarrow R \approx 330\,\Omega$).
- **Common Failure Modes:** Overheated/drifted values, wrong decade installed ($10\,\Omega$ vs $10\,\text{k}\Omega$), open solder joints on 0402/0603 pads.

### 1.2 Capacitors
- **Primary Roles:** Local IC power decoupling, bulk energy storage, RC low-pass filtering ($f_c = \frac{1}{2\pi R C}$), crystal load capacitance, switch debouncing.
- **Dielectric Selection:**
  - **C0G / NP0:** Zero voltage coefficient, minimal temperature drift — use for crystal oscillators, ADC filters, and timing networks.
  - **X7R / X5R:** High volumetric capacitance, suffers DC bias derating (a $10\,\mu\text{F}$ 0603 rated at $6.3\,\text{V}$ can drop $>50\%$ at $3.3\,\text{V}$ DC) — use for power decoupling with $2\times$ voltage margin.
  - **Y5V / Z5U:** Avoid in embedded designs due to severe capacitance loss over temperature and DC bias.
- **Decoupling Placement Rule:** Place $100\,\text{nF}$ X7R ceramic capacitors within $2\text{--}3\,\text{mm}$ of every MCU $V_{\text{DD}}/V_{\text{SS}}$ pin pair, paired with $4.7\,\mu\text{F}\text{--}10\,\mu\text{F}$ bulk per power domain.

### 1.3 Inductors
- **Primary Roles:** Buck/boost DC-DC converter energy storage, LC supply filtering, ferrite beads for high-frequency EMI suppression on analog $V_{\text{DDA}}$ rails.
- **Critical Ratings:**
  - **Saturation Current ($I_{\text{sat}}$):** Core permeability collapses above $I_{\text{sat}}$, causing sharp current spikes in switching regulators. Size $I_{\text{sat}} \ge 1.3\times I_{\text{peak}}$.
  - **DC Resistance ($R_{\text{DC}}$):** Governs $I^2 R$ conduction losses and thermal rise.
  - **Self-Resonant Frequency (SRF):** Above SRF, parasitic winding capacitance dominates and the inductor behaves capacitively.

### 1.4 Diodes
- **Silicon PN (1N4148, 1N4007):** $V_F \approx 0.65\text{--}0.75\,\text{V}$. Used for general rectification and inductive flyback clamping across relays/solenoids.
- **Schottky (SS14, BAT54):** $V_F \approx 0.25\text{--}0.45\,\text{V}$, fast reverse recovery. Ideal for reverse-polarity protection, OR-ing power rails, and DC-DC freewheeling. Watch higher reverse leakage current ($I_R$) at elevated temperatures.
- **Zener & TVS Diodes:** Zener regulates/clamps low-power references; **TVS (Transient Voltage Suppression)** absorbs high-energy ESD/inductive surges on USB, CAN, RS-485, and external sensor lines.

### 1.5 MOSFETs (N-Channel & P-Channel)
- **Logic-Level Gate Drive Check:** Never drive a standard $V_{\text{GS(th)}} = 2\text{--}4\,\text{V}$ MOSFET directly from a $3.3\,\text{V}$ MCU GPIO unless the datasheet guarantees low $R_{\text{DS(on)}}$ at $V_{\text{GS}} = 2.5\,\text{V}$ or $3.3\,\text{V}$.
- **Low-Side N-MOSFET Switch Topology:**
  - Load between $+V_{\text{supply}}$ and Drain; Source tied directly to GND.
  - Series gate resistor ($R_G = 22\,\Omega\text{--}100\,\Omega$) limits GPIO peak charging current and damps gate ringing.
  - Gate pull-down resistor ($R_{\text{PD}} = 10\,\text{k}\Omega\text{--}100\,\text{k}\Omega$) keeps the MOSFET OFF while MCU pins are high-Z during reset.
- **Inductive Loads (Motors, Relays, Solenoids):** Always place a fast flyback diode (cathode to $+V_{\text{supply}}$, anode to Drain) directly across the inductive load to clamp $V = L \frac{di}{dt}$ transients.

---

## 2. Pull-Up / Pull-Down Sizing & Voltage Dividers

### 2.1 Digital Pull-Up / Pull-Down Resistors
| Use Case | Typical Value | Engineering Rationale |
| :--- | :--- | :--- |
| General GPIO input / reset pin | $10\,\text{k}\Omega$ | Strong enough against ambient noise ($I \approx 330\,\mu\text{A}$ at $3.3\,\text{V}$), negligible static draw |
| Battery / ultra-low-power wake pin | $47\,\text{k}\Omega\text{--}100\,\text{k}\Omega$ | Minimizes sleep current; keep PCB traces short to avoid capacitive coupling |
| Industrial / noisy off-board switch | $1\,\text{k}\Omega\text{--}4.7\,\text{k}\Omega$ | Higher wetting current and lower impedance against EMI |

### 2.2 I2C Open-Drain Pull-Up Sizing
I2C lines are actively pulled LOW and passively pulled HIGH by $R_{pu}$ against total bus capacitance $C_{\text{bus}}$ (PCB traces + pin capacitances + connector):

$$R_{pu(\min)} = \frac{V_{\text{CC}} - V_{\text{OL(max)}}}{I_{\text{OL}}}, \qquad R_{pu(\max)} = \frac{t_r}{0.8473 \cdot C_{\text{bus}}}$$

- For **Standard Mode ($100\,\text{kHz}$):** $t_{r(\max)} = 1000\,\text{ns}$.
- For **Fast Mode ($400\,\text{kHz}$):** $t_{r(\max)} = 300\,\text{ns}$.
- **Example ($3.3\,\text{V}$, Fast Mode, $C_{\text{bus}} = 50\,\text{pF}$, $I_{\text{OL}} = 3\,\text{mA}$, $V_{\text{OL}} = 0.4\,\text{V}$):**
  - $R_{pu(\min)} = \frac{3.3 - 0.4}{0.003} \approx 967\,\Omega$
  - $R_{pu(\max)} = \frac{300 \times 10^{-9}}{0.8473 \times 50 \times 10^{-12}} \approx 7.08\,\text{k}\Omega$
  - **Choice:** $2.2\,\text{k}\Omega$ or $4.7\,\text{k}\Omega$ depending on measured rise time on the oscilloscope.

### 2.3 Voltage Dividers (Level Shifting & ADC Sensing)
$$V_{\text{out}} = V_{\text{in}} \cdot \frac{R_2}{R_1 + R_2}, \qquad R_{\text{eq}} = R_1 \parallel R_2$$

- **ADC Input Impedance Rule:** Keep $R_{\text{eq}}$ below the MCU ADC maximum source impedance (typically $\le 10\,\text{k}\Omega$ for STM32 SAR ADCs at fast sampling times), or buffer with a $100\,\text{nF}$ sampling capacitor / unity-gain op-amp.
- **Unidirectional 5V-to-3.3V Digital Level Shifting:** $R_1 = 1.8\,\text{k}\Omega$, $R_2 = 3.3\,\text{k}\Omega \Rightarrow V_{\text{out}} = 5\,\text{V} \cdot \frac{3.3}{5.1} = 3.24\,\text{V}$. Only suitable for low-to-moderate frequencies ($\le 1\,\text{MHz}$) due to $R_{\text{eq}} \cdot C_{\text{in}}$ RC rounding.

---

## 3. Power Rail Debugging Protocol

Never connect an expensive MCU or SoC to an unverified power rail. Follow this bring-up sequence:

1. **Cold Resistance Check (Power OFF):** Measure resistance from every power rail ($+12\,\text{V}$, $+5\,\text{V}$, $+3.3\,\text{V}$, $+1.8\,\text{V}$) to `GND`. Any reading $< 10\,\Omega$ (excluding low-voltage high-current SoC core rails) indicates a solder bridge, reversed tantalum/electrolytic capacitor, or shorted TVS/MCU.
2. **Current-Limited First Power-Up:** Set bench PSU current limit to $50\text{--}100\,\text{mA}$ above expected idle draw (e.g., $100\,\text{mA}$ for a bare STM32 board). Watch for immediate CC (constant-current) mode tripping.
3. **DC Regulation & Dropout Verification:** Confirm rail voltages within $\pm 3\%$ ($3.20\,\text{V}\text{--}3.40\,\text{V}$ for $3.3\,\text{V}$). Verify $V_{\text{in}} \ge V_{\text{out}} + V_{\text{dropout}}$ on LDOs under load.
4. **AC Ripple & Transient Check (Oscilloscope):** Set channel to **AC coupling**, $20\,\text{MHz}$ bandwidth limit, and use the short ground spring clip (not the long alligator ground lead). Verify LDO ripple $< 20\,\text{mV}_{\text{pp}}$ and buck converter ripple $< 50\,\text{mV}_{\text{pp}}$.
5. **Brownout & Reset Behavior:** Verify `NRST` rises cleanly after $V_{\text{DD}}$ stabilizes and stays above $V_{\text{IH}}$ without glitches during peripheral load switching.

---

## 4. Digital Multimeter (DMM) Diagnostic Checklist

- [ ] **Continuity / Ground Integrity:** Verify $< 0.5\,\Omega$ between bench PSU negative, breadboard/PCB ground planes, and sensor module `GND`.
- [ ] **Diode Mode Checks (Power OFF):**
  - Test MCU GPIO ESD protection diodes (red probe on `GND`, black on GPIO pin $\rightarrow$ expect $0.4\text{--}0.7\,\text{V}$; reverse $\rightarrow$ OL). A $0.00\,\text{V}$ reading indicates a blown ESD clamp/pin.
  - Test Schottky/flyback diodes in-circuit for shorts.
- [ ] **Voltage Drops Across Current Paths:** Measure voltage across series ferrite beads, polyfuses, or breadboard jumper wires under load — excessive drop ($> 50\,\text{mV}$) reveals high-resistance contacts.
- [ ] **Floating Input Detection:** If a digital input pin drifts slowly between $0.8\,\text{V}$ and $2.2\,\text{V}$ or toggles when touched, a pull-up/pull-down resistor is missing or disconnected.
- [ ] **Current Measurement Safety:** Move the red lead back from the `10A`/`mA` jack to `V/Ω` immediately after measuring current to prevent shorting rails on the next voltage check.

---

## 5. Logic Analyzer & Oscilloscope Troubleshooting Checklist

### 5.1 Setup & Grounding
- [ ] **Shared Ground Reference:** Connect at least one logic analyzer `GND` lead directly to the device-under-test ground near the signal header (use multiple `GND` leads for SPI $> 10\,\text{MHz}$).
- [ ] **10x Probe Compensation & Short Ground Spring:** On an oscilloscope, use $10\times$ attenuation for high-speed clocks/PWM (reduces capacitive loading from $\sim 100\,\text{pF}$ to $\sim 10\text{--}15\,\text{pF}$), verify flat $1\,\text{kHz}$ square-wave probe compensation before measuring overshoot, and swap long alligator ground leads for a short ground spring to avoid artificial ringing.
- [ ] **Sample Rate Rule ($4\times$ to $10\times$ Nyquist):** Sample at least $4\times$ (ideally $10\times$) the highest clock or baud rate (e.g., $\ge 4\,\text{MHz}$ for $400\,\text{kHz}$ I2C; $\ge 24\,\text{MHz}$ for $4\,\text{MHz}$ SPI).
- [ ] **Logic Threshold Verification:** Configure the analyzer threshold voltage to match the bus logic level ($\approx 1.65\,\text{V}$ for $3.3\,\text{V}$ CMOS, $\approx 0.9\,\text{V}$ for $1.8\,\text{V}$ logic).

### 5.2 Protocol-Specific Fault Signatures
- **UART:**
  - *Symptom:* Garbled bytes or framing errors $\rightarrow$ Check TX/RX crossover, common ground, and actual bit duration ($1 / \text{baud}$, e.g., $8.68\,\mu\text{s}$ at $115200\,\text{bps}$; $> 2\%$ clock error causes framing drift).
- **SPI:**
  - *Symptom:* Off-by-one bit shifts or $0\text{xFF}/0\text{x00}$ reads $\rightarrow$ Verify `CPOL`/`CPHA` mode (0, 1, 2, or 3), `CS` assertion timing before first `SCLK` edge, and `MOSI`/`MISO` direction.
- **I2C:**
  - *Symptom:* Permanent `NACK` on address byte $\rightarrow$ Check 7-bit vs 8-bit shifted slave address, verify both `SDA` and `SCL` idle HIGH at $3.3\,\text{V}$, and inspect for slow RC rise times on an oscilloscope.
  - *Symptom:* `SDA` stuck LOW after MCU reset $\rightarrow$ Slave mid-byte lockup; bit-bang 9 `SCL` clock pulses followed by a `STOP` condition to release the bus.
- **CAN:**
  - *Symptom:* Dominant bus lockup or continuous error frames $\rightarrow$ Verify $120\,\Omega$ termination resistors at **both** physical ends of the twisted pair ($60\,\Omega$ measured DC resistance across `CANH`/`CANL` with power off), matching bit timing/sample point ($\approx 75\%\text{--}87.5\%$), and transceiver standby/slope-control pins.
