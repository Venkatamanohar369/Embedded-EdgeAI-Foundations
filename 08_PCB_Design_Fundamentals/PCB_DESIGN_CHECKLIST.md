# Pre-Fabrication PCB Design Checklist (ERC, Layout & Gerber Sign-Off)

Run this checklist before sending any Gerber/drill archive to a PCB manufacturer.

---

## 1. Schematic & Electrical Rules Check (ERC)
- [ ] **Power Rails & Symbols:** Every net (`+5V`, `+3V3`, `GND`, `VDDA`) uses consistent power symbols; no accidental rail-to-rail shorts.
- [ ] **ERC Zero Errors:** All intentional unconnected pins carry a No-Connect (`X`) flag; power pins have proper power flags.
- [ ] **Decoupling Capacitors:** $100\,\text{nF}$ X7R ceramic cap per IC `VDD`/`VSS` pair plus $4.7\text{--}10\,\mu\text{F}$ bulk per power domain.
- [ ] **Pull-Ups / Pull-Downs:** `I2C` lines (`SDA`/`SCL`) have pull-ups sized via [`hardware_sizing_calc.py`](../00_Electronics_And_Troubleshooting/hardware_sizing_calc.py); `NRST`, `BOOT0`, and MOSFET gates are never floating.
- [ ] **USB / External I/O Protection:** USB-C includes $5.1\,\text{k}\Omega$ `CC1`/`CC2` pull-downs to `GND` and ESD/TVS clamping on `D+`/`D-`.
- [ ] **Debug & Test Points:** Exposed `GND`, `3V3`, `SWDIO`, `SWCLK`, `TX`, and `RX` pads or headers for bring-up and logic analyzer probing.

---

## 2. Footprints & Mechanical Fit
- [ ] **1:1 Paper Print Test:** Print the top copper + silkscreen at 100% scale and physically set connectors, switches, mounting holes, and ICs onto the printout.
- [ ] **Datasheet Pinout Match:** Confirm Pin 1, cathode/anode (diodes & LEDs), and pin numbering (`BCE` / `GDS` / `Vin-GND-Vout`) on SOT-23, QFN, and connector footprints.
- [ ] **Mounting Holes & Enclosure:** M2/M3 holes sit inside mechanical keepout zones with adequate screw-head clearance ($\ge 1.5\,\text{mm}$ radial keepout).
- [ ] **Hand-Solder Clearance:** Leave at least $1.5\,\text{mm}$ around tall connectors/capacitors if hand-soldering passives nearby.

---

## 3. Placement, Routing & DRC
- [ ] **Trace Width & Via Ampacity:** Power rails and vias verified using [`pcb_design_calc.py`](./pcb_design_calc.py) for $\Delta T \le 10^\circ\text{C}$ and acceptable voltage drop.
- [ ] **Decoupling Loop Order:** Power via $\rightarrow$ decoupling cap pad $\rightarrow$ IC `VDD` pin (cap closest to pin), with short via return to `GND` plane.
- [ ] **Crystal Oscillator:** Crystal + `C0G` load caps within $3\text{--}5\,\text{mm}$ of MCU `OSC_IN`/`OSC_OUT`; no high-speed or switching traces routed underneath.
- [ ] **Ground Plane Integrity:** Continuous `GND` reference plane underneath fast signals (`SPI`, `USB`, `SWD`, clocks); top/bottom `GND` pours stitched with vias.
- [ ] **Thermal Reliefs:** Through-hole `GND` pads use thermal relief spokes so hand soldering does not cold-joint.
- [ ] **Zero DRC Violations:** Run EDA DRC and [`pcb_drc_audit.py`](./pcb_drc_audit.py) — zero unrouted nets, zero clearance/annular-ring/edge-clearance violations.

---

## 4. Silkscreen & Gerber Final Inspection
- [ ] **Polarity & Pin 1 Visible Outside Part:** Diode cathode bars, LED polarity, IC Pin-1 dots, and `+` markers remain visible after parts are soldered.
- [ ] **Board Metadata:** Board title, revision (`Rev A`), date, and connector pin labels (`GND`, `3V3`, `TX`, `RX`) clearly marked.
- [ ] **Silkscreen Clipped:** Zero silkscreen ink overlapping exposed solder pads.
- [ ] **Gerber Viewer Sanity Check:** Open all exported `.gbr` and `.drl` files in an independent Gerber viewer (e.g., KiCad GerbView):
  - Verify `Edge.Cuts` forms a single closed outline.
  - Verify drill holes align cleanly centered inside pads and vias.
  - Verify solder mask openings expose every SMD/THT pad and tent vias as intended.
