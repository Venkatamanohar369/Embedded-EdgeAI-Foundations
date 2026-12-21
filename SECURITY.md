# Security Policy

## Supported Scope

`Embedded-EdgeAI-Foundations` provides reference embedded C11 firmware modules,
Embedded Linux driver scaffolds, Python Edge AI / IIoT utilities, PCB sizing
calculators, and documentation.

Because this repository targets learning, simulation, and hardware bring-up on
microcontrollers and edge hosts, only the latest `main` branch receives security
fixes and static-analysis hardening.

## Reporting a Vulnerability

If you discover a security issue—such as:

- Buffer overflows, integer overflows, or undefined behavior in C11 modules
- Unsafe parsing or path-traversal issues in Python Edge AI / IIoT scripts
- Credential leakage or unsafe defaults in telemetry/RTSP examples
- Kernel-space memory safety flaws in `04_Embedded_Linux_Drivers/`

Please **do not open a public GitHub issue**. Instead:

1. Report it privately using **GitHub Private Vulnerability Reporting** under
   the **Security → Advisories → Report a vulnerability** tab of this
   repository:
   `https://github.com/Venkatamanohar369/Embedded-EdgeAI-Foundations/security/advisories/new`
2. Include the affected file path, reproduction steps or minimal test case, and
   suggested remediation if available.

## Response Timeline

- **Initial acknowledgment:** within 5 business days
- **Triage & severity assessment:** within 10 business days
- **Fix & disclosure coordination:** as soon as a verified patch passes CI
  (`ASan`/`UBSan`, `cppcheck`, ARM Cortex-M4 cross-compile, and Python tests)

## Hardware & High-Voltage Safety Notice

PCB clearance calculations (`08_PCB_Design_Fundamentals/pcb_design_calc.py`) and
bench bring-up guides (`00_Electronics_And_Troubleshooting/`) are educational
references. Always verify mains-voltage isolation, creepage/clearance, and
applicable regulatory standards (IEC 62368-1, UL, etc.) before energizing any
high-voltage hardware.
