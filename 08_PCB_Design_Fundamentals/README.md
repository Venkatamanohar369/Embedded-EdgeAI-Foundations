# Stage 08 — PCB Design Fundamentals & Hardware Layout

A beginner-to-production Printed Circuit Board (PCB) engineering module bridging breadboard/bench circuits ([Stage 00](../00_Electronics_And_Troubleshooting/)) and physical STM32 / Edge-AI hardware.

> **Start here if you are new to PCB design:** Read [`pcb_fundamentals_beginners.txt`](./pcb_fundamentals_beginners.txt) for a plain-text, jargon-free walkthrough of PCB anatomy, schematic rules, footprints, placement, routing, and top beginner pitfalls.

---

## 1. Standard PCB Stackups

### 1.1 Beginner 2-Layer Stackup ($1.6\,\text{mm}$ FR-4, $1\,\text{oz}$ Copper)
Best for LED breakouts, simple sensor boards, UART/I2C adapters, and low-speed MCU boards:

| Layer | Role | Routing Discipline |
| :--- | :--- | :--- |
| **Top (`F.Cu`)** | Components, signal traces, short power branches | Place all SMDs on Top; route 90%+ of signals here |
| **Core ($1.6\,\text{mm}$ FR-4)** | Dielectric insulator ($\varepsilon_r \approx 4.4$) | Mechanical rigidity; large height limits controlled impedance |
| **Bottom (`B.Cu`)** | Solid `GND` copper pour + short jumper crossings | Avoid slicing the ground plane with long traces; stitch with GND vias |

### 1.2 Recommended 4-Layer Stackup ($1.6\,\text{mm}$ FR-4, Signal / GND / PWR / Signal)
Strongly recommended for STM32F4/H7 boards, USB Full/High-Speed, CAN-FD, switching buck converters, and mixed-signal Edge-AI carrier boards:

| Layer | Role | Engineering Benefit |
| :--- | :--- | :--- |
| **L1 (`F.Cu`)** | Primary components + critical signals | Tight reference ($h \approx 0.1\text{--}0.2\,\text{mm}$ prepreg) to L2 `GND` enables $50\,\Omega$ / $90\,\Omega$ impedance |
| **L2 (`In1.Cu`)** | **Unbroken Solid `GND` Plane** | Lowest-inductance return path; shields L1 signals from L3/L4 noise |
| **L3 (`In2.Cu`)** | Power Plane (`+3V3`, `+5V`, `+VBUS` zones) | Clean, low-resistance power distribution without routing clutter |
| **L4 (`B.Cu`)** | Secondary signals + `GND` pour | Low-speed GPIO, test points, and additional decoupling caps |

---

## 2. Quick-Reference Design Rules (1 oz Copper Baseline)

| Parameter | Beginner Safe Target | Typical Low-Cost Fab Min | Notes |
| :--- | :--- | :--- | :--- |
| **Signal Trace Width** | $0.25\,\text{mm}$ ($10\,\text{mil}$) | $0.127\text{--}0.15\,\text{mm}$ ($5\text{--}6\,\text{mil}$) | Easy etching and zero hairline defects |
| **Trace-to-Trace Clearance** | $0.20\,\text{mm}$ ($8\,\text{mil}$) | $0.127\text{--}0.15\,\text{mm}$ ($5\text{--}6\,\text{mil}$) | Increase for $> 30\,\text{V}$ per IPC-2221 |
| **Logic Power Rail ($< 1\,\text{A}$)** | $0.50\text{--}0.80\,\text{mm}$ ($20\text{--}32\,\text{mil}$) | $0.40\,\text{mm}$ | Verify $\Delta T \le 10^\circ\text{C}$ and IR drop |
| **Standard Via (Drill / Pad)** | $0.30\,\text{mm} / 0.60\,\text{mm}$ | $0.20\text{--}0.30\,\text{mm} / 0.45\,\text{mm}$ | Ensures $\ge 0.15\,\text{mm}$ annular ring |
| **Copper-to-Board-Edge** | $0.50\,\text{mm}$ | $0.30\,\text{mm}$ | Prevents exposed copper during V-scoring/routing |
| **Silkscreen Line / Height** | $0.15\,\text{mm}$ width / $1.0\,\text{mm}$ height | $0.15\,\text{mm} / 0.8\,\text{mm}$ | Keep off exposed copper pads |
| **Decoupling Placement** | $\le 2\text{--}3\,\text{mm}$ from IC `VDD`/`VSS` | — | Route `VDD` pin $\rightarrow$ cap pad $\rightarrow$ via |

---

## 3. Module Inventory

- [`pcb_fundamentals_beginners.txt`](./pcb_fundamentals_beginners.txt) — Step-by-step plain-text primer covering PCB layers, schematic habits, SMD packages, placement, routing, Gerbers, and top 10 beginner mistakes.
- [`pcb_design_calc.py`](./pcb_design_calc.py) — Engineering CLI & library implementing IPC-2221 trace width & voltage drop, IPC-2152 via current & aspect ratio, IPC-2221 voltage clearance, microstrip/differential impedance estimation, and IC decoupling summaries.
- [`fab_design_rules.json`](./fab_design_rules.json) — Machine-readable manufacturing rule presets (beginner 2-layer, standard 2-layer, 4-layer controlled-impedance).
- [`pcb_drc_audit.py`](./pcb_drc_audit.py) — Automated board-spec DRC auditor checking trace, spacing, drill, annular ring, edge clearance, and silkscreen against [`fab_design_rules.json`](./fab_design_rules.json).
- [`starter_stm32_breakout_bom.csv`](./starter_stm32_breakout_bom.csv) & [`sample_board_spec.json`](./sample_board_spec.json) — Reference STM32 + USB-C + 3.3V LDO + SWD starter board BOM and geometry spec.
- [`PCB_DESIGN_CHECKLIST.md`](./PCB_DESIGN_CHECKLIST.md) — Pre-fabrication ERC, layout, silkscreen, and Gerber inspection checklist.
- [`BOARD_BRINGUP_AND_SOLDERING.md`](./BOARD_BRINGUP_AND_SOLDERING.md) — Bare-board continuity tests, SMD hand-soldering sequence, and first-power smoke-test guide.

---

## 4. CLI Usage Examples

```bash
# 1. Size a 2.5 A external 1 oz power trace for <= 10 C rise over 40 mm
python 08_PCB_Design_Fundamentals/pcb_design_calc.py trace --current 2.5 --temp-rise 10 --copper-oz 1.0 --length-mm 40

# 2. Check a 0.30 mm drill via carrying 1.2 A on a 1.6 mm board
python 08_PCB_Design_Fundamentals/pcb_design_calc.py via --drill-mm 0.30 --current 1.2 --board-thickness-mm 1.6

# 3. Estimate IPC-2221 clearance for 48 V industrial rail (coated external)
python 08_PCB_Design_Fundamentals/pcb_design_calc.py clearance --voltage 48 --surface external_coated

# 4. Estimate 4-layer microstrip & USB 90-ohm differential pair geometry
python 08_PCB_Design_Fundamentals/pcb_design_calc.py impedance --width-mm 0.25 --height-mm 0.18 --er 4.2 --spacing-mm 0.20

# 5. Audit a board spec JSON against standard 2-layer fab capabilities
python 08_PCB_Design_Fundamentals/pcb_drc_audit.py 08_PCB_Design_Fundamentals/sample_board_spec.json --profile standard_2layer
```

---

## 5. Verification

Run the automated PCB unit tests alongside the repository suite:

```bash
python -B -m unittest tests/test_pcb_design.py -v
```
