# Hospital Patient Care Management System (`hospital-care-cpp17`)


<!-- gkh-badges -->
[![CI](https://github.com/Zselyka/hospital-care-cpp17/actions/workflows/ci.yml/badge.svg)](https://github.com/Zselyka/hospital-care-cpp17/actions/workflows/ci.yml) [![Release](https://img.shields.io/github/v/release/Zselyka/hospital-care-cpp17?style=flat-square&color=1F4E79)](https://github.com/Zselyka/hospital-care-cpp17/releases) [![License: MIT](https://img.shields.io/badge/License-MIT-374151.svg?style=flat-square)](./LICENSE) ![C%2B%2B17](https://img.shields.io/badge/C%2B%2B17-Rule--of--Five%20%7C%204%20Manual%20ADTs-00599C?style=flat-square) [![Writeup](https://img.shields.io/badge/Case%20Study-khgan.com-1F4E79?style=flat-square)](https://khgan.com/writing/hospital-care-cpp17-and-quizmaster-fullstack/)

> **Companion Technical Case Study**: [Hospital Care C++17 & Full-Stack Architecture Writeup](https://khgan.com/writing/hospital-care-cpp17-and-quizmaster-fullstack/) · **Security Policy**: [`SECURITY.md`](./SECURITY.md)

A clean, portable, cross-platform **C++17** refactor of the four-department Hospital Patient Care Management System—highlighting the **Medical Supply Manager (`SupplyStack`)** LIFO stack module with bounded capacity, low-stock/expiry alerting, and atomic RFC-4180 CSV persistence.

## Four-Department Data Structure Architecture

| Hospital Department | Class (`namespace hospital`) | Underlying Structure | Core Operations | Time Complexity |
| :--- | :--- | :--- | :--- | :--- |
| **Patient Admission Clerk** | `PatientQueue` | Singly-linked FIFO Queue (`front_`, `rear_`) | `admit()`, `discharge()`, `peek()` | `O(1)` enqueue/dequeue (`O(n)` duplicate check) |
| **Medical Supply Manager** *(Owned Role)* | `SupplyStack` | Singly-linked LIFO Stack (`top_`) | `push()`, `pop()`, `checkAlerts()`, `saveToCsv()` / `loadFromCsv()` | `O(1)` push/pop (`O(n)` batch uniqueness & alerts) |
| **Emergency Department Officer** | `PriorityEmergency` | Sorted Priority Linked Queue (`head_`) | `logCase()`, `processCritical()`, `peekCritical()` | `O(n)` sorted triage insert, `O(1)` critical dispatch |
| **Ambulance Dispatcher** | `CircularAmbulance` | Circular Singly-Linked Queue (`rear_`) | `registerAmbulance()`, `rotateShift()`, `removeAmbulance()` | `O(1)` append & shift rotation, `O(n)` lookup/unlink |

## Engineering Hardening Over the Original Academic Prototype

1. **Rule-of-Five Memory Safety**: Every custom linked container owns raw heap nodes with an explicit destructor, deleted copy constructor/copy-assignment (eliminating accidental shallow-copy double-free UB), and `noexcept` move semantics.
2. **Cross-Platform C++17 Hygiene**: Removed global `using namespace std;` from all headers, replaced C-style `NULL` with `nullptr`, eliminated `system("cls")` / `system("clear")` shell calls and Windows-only `localtime_s` branches, and cast all `<cctype>` arguments through `static_cast<unsigned char>`.
3. **Featured Medical Supply Manager Upgrades (`supply.hpp` / `supply.cpp`)**:
   - Replaced `void addSupply(...)` (which previously allowed the caller menu to print `"Supply added successfully"` even after duplicate-batch rejection) with typed `SupplyStatus` return codes.
   - Added bounded stack overflow protection (`CapacityExceeded`), ISO-8601 `YYYY-MM-DD` validation with leap-year checking, timezone-independent Gregorian day-delta expiry & low-stock alerts (`checkAlerts`), and atomic RFC-4180 CSV persistence (`saveToCsv` / `loadFromCsv`) that preserves exact LIFO top-to-bottom stack order.
4. **Deterministic Triage & Persistent Session State**: Replaced coarse 1-second `time(NULL)` emergency tie-breaking with monotonic `sequence_id` tickets, stripped stdout logging out of `~PriorityEmergency()`, elevated all four department containers from ephemeral submenu locals into session-scoped state in `main.cpp`, and made `size()` `O(1)` across all four structures.

## Repository Layout

```text
hospital-care-cpp17/
├── include/
│   ├── patient.hpp        # FIFO PatientQueue (PXXX validation, bounded capacity)
│   ├── supply.hpp         # Featured LIFO SupplyStack (BXXX, low-stock/expiry alerts, CSV I/O)
│   ├── emergency.hpp      # ESI 1..5 PriorityEmergency with deterministic FIFO tie-breaking
│   └── ambulance.hpp      # CircularAmbulance shift-rotation ring (AXXX, O(1) rotation)
├── src/
│   ├── patient.cpp
│   ├── supply.cpp
│   ├── emergency.cpp
│   ├── ambulance.cpp
│   └── main.cpp           # Deterministic --demo showcase + EOF-safe interactive CLI
├── tests/
│   └── test_hospital.cpp  # Self-contained 5-suite C++17 assertion test runner
├── Makefile               # -std=c++17 -O2 -Wall -Wextra -Wpedantic
├── Dockerfile             # Multi-stage alpine:3.21 builder/test-gate + minimal non-root runtime
└── README.md
```

## Quick Start

```bash
# Build main binary with strict C++17 warnings enabled
make

# Run self-contained unit test suite across all 4 data structures
make test

# Run deterministic non-interactive showcase (--demo)
make demo

# Launch interactive CLI menu
./hospital_care
```

### Multi-Stage Docker Build (ARM64 & AMD64)

```bash
docker build -t hospital-care-cpp17:latest .
docker run --rm hospital-care-cpp17:latest
```
