# Bare-Board Inspection, SMD Soldering & First Power-Up Guide

When fabricated PCBs arrive from the manufacturer, follow this staged assembly and bring-up procedure so a hidden short or reversed component never destroys your MCU.

---

## 1. Bare-Board Inspection (Before Soldering Anything)
1. **Visual Check Under Magnification:** Inspect fine-pitch pads (`LQFP`, `USB-C`) for copper slivers, missing solder mask bridges, or mis-registered drill holes.
2. **Bare-Board Shorts Check (DMM Continuity):**
   - Probe `+5V` to `GND`, `+3V3` to `GND`, and `+5V` to `+3V3`.
   - Every rail pair must read **open circuit (`OL` / $> 100\,\text{k}\Omega$)** on an unpopulated board.
3. **Ground Plane Continuity:** Verify $< 0.5\,\Omega$ between `GND` test points across opposite corners of the PCB.

---

## 2. Staged Soldering Order (Power First, Logic Second)
Solder and validate the board **one subsystem at a time** instead of populating everything at once:

### Stage A — Power Input & Regulator Only
1. Populate protection diodes (`D1`), voltage regulator (`U2`), input/output bulk capacitors, and power LED + resistor.
2. **Clean Flux Residue:** Wipe with $99\%$ isopropyl alcohol (IPA) and an ESD-safe brush; inspect joints under magnification for bridges.
3. **Cold Resistance Check:** Confirm `5V`-to-`GND` and `3V3`-to-`GND` resistance is $> 1\,\text{k}\Omega$ (not a solder bridge).
4. **Current-Limited Bring-Up:** Set bench PSU to $5.0\,\text{V}$ with a **$50\,\text{mA}$ current limit**. Confirm `+3V3` measures $3.25\text{--}3.35\,\text{V}$ and power LED lights cleanly.

### Stage B — MCU, Crystal & Debug Header
1. Disconnect power completely before soldering again.
2. **LQFP Tack-and-Drag Technique:**
   - Apply a thin line of tacky no-clean flux across the pads.
   - Align Pin 1 carefully and tack two opposite corner pins.
   - Drag a small bead of solder along each side; wick away any bridges with copper solder braid + fresh flux.
3. Populate decoupling capacitors (`C3–C6`), crystal + `C0G` load caps, `BOOT0`/`NRST` passives, and `SWD` header (`J2`).
4. **Repeat Cold Check & Current-Limited Power-Up:** Set PSU limit to **$100\,\text{mA}$**, power on, and verify `3V3` stays solid and `U1` stays cool to the touch.
5. **SWD Probe Test:** Connect ST-Link / J-Link to `SWDIO`/`SWCLK`/`GND`/`3V3` and verify MCU IDCODE detection before populating external sensors or USB loads.

---

## 3. Oscilloscope & Protocol Bring-Up Handoff
Once `SWD` flashes a minimal blink/UART firmware image:
- Verify rail ripple ($< 20\,\text{mV}_{\text{pp}}$ on LDO, $< 50\,\text{mV}_{\text{pp}}$ on buck) using a $10\times$ scope probe and short ground spring.
- Verify `HSE` crystal oscillation / UART `TX` baud timing ($115200\,\text{bps} \approx 8.68\,\mu\text{s/bit}$).
- Continue full bench diagnostics using [`COMPONENTS_AND_DEBUGGING.md`](../00_Electronics_And_Troubleshooting/COMPONENTS_AND_DEBUGGING.md).
