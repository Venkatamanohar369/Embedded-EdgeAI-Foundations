# Contributing to Embedded-EdgeAI-Foundations

Thank you for helping improve this bare-metal-to-Edge-AI engineering reference!
Contributions of all sizes are welcome—from typo fixes and wiring diagrams to
new protocol decoders, RTOS examples, PCB calculators, and unit tests.

---

## 1. Before You Start

- Browse [`docs/ROADMAP.md`](./docs/ROADMAP.md) for concrete open ideas and
  beginner-friendly tasks.
- Review [`docs/ARCHITECTURE_AND_STANDARDS.md`](./docs/ARCHITECTURE_AND_STANDARDS.md)
  so your change matches the repository's zero-heap C11 and Python standards.
- Check existing [Issues](https://github.com/Venkatamanohar369/Embedded-EdgeAI-Foundations/issues)
  before starting major work so efforts do not overlap.

---

## 2. Local Development Setup

### Prerequisites

- **C compiler:** GCC 11+ or Clang (supports `-std=c11 -Wall -Wextra -Wpedantic -Werror`)
- **Python:** Python 3.10+ (standard library only for core unit tests)
- **Optional (CI parity):**
  - `cppcheck` (static analysis)
  - `arm-none-eabi-gcc` (ARM Cortex-M4 cross-compile verification)
  - `make`

### Clone & Run Tests

```bash
git clone https://github.com/Venkatamanohar369/Embedded-EdgeAI-Foundations.git
cd Embedded-EdgeAI-Foundations

# Run C11 + Python unit tests
make test

# Run AddressSanitizer & UndefinedBehaviorSanitizer checks (Linux/macOS)
make test-sanitizers
```

Without `make` (e.g., Windows PowerShell):

```powershell
python -B -m unittest discover -s tests -p "test_*.py" -v
```

---

## 3. Coding & Design Standards

### Embedded C11 Modules (`01_`, `02_`, `03_`, `07_`)

- Compile cleanly with `-std=c11 -Wall -Wextra -Wpedantic -Werror` and zero
  `cppcheck` findings (including `constVariablePointer` and style checks).
- **Zero dynamic heap allocation:** Never use `malloc`, `calloc`, `realloc`, or
  `free` in core firmware modules. Use caller-owned static buffers.
- Use explicit fixed-width integer types (`stdint.h`), `const`-correct pointers,
  and explicit bounds/pointer checks on every public API.
- Add host-runnable unit tests in [`tests/test_embedded_c.c`](./tests/test_embedded_c.c).

### Python Modules (`00_`, `02_`, `05_`, `06_`, `07_`, `08_`)

- Target Python 3.10+ with `from __future__ import annotations`, type hints,
  `dataclasses`, and `pathlib`.
- Prefer standard-library implementations for calculators, validators, and CLI
  tools so contributors can run them with zero setup.
- Add unit tests under [`tests/`](./tests/) matching `test_*.py`.

### Documentation & Hardware Guides

- Include real units, failure modes, datasheet assumptions, and reproducible
  verification steps.
- Keep diagrams and checklists scannable and accurate against the code.

---

## 4. Commit & Pull Request Workflow

1. Create a focused feature branch: `git checkout -b feat/short-description`
2. Write clear [Conventional Commits](https://www.conventionalcommits.org/):
   - `feat(scope): add new capability`
   - `fix(scope): fix bug or static analysis issue`
   - `docs(scope): improve documentation or checklists`
   - `test(scope): add or expand unit tests`
   - `chore(scope): update CI, templates, or repo tooling`
3. Verify all host C11 and Python tests pass locally before opening a PR.
4. Fill out every applicable item in the Pull Request template checklist.

---

## 5. Community Guidelines

Participation in this project is governed by our
[Code of Conduct](./CODE_OF_CONDUCT.md). By contributing, you agree that your
contributions will be licensed under the repository's [MIT License](./LICENSE).
