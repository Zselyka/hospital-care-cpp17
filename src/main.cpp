#include "ambulance.hpp"
#include "emergency.hpp"
#include "patient.hpp"
#include "supply.hpp"

#include <cctype>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

namespace {

std::string trimCopy(const std::string& input) {
    std::size_t start = 0;
    while (start < input.size() &&
           std::isspace(static_cast<unsigned char>(input[start])) != 0) {
        ++start;
    }
    std::size_t end = input.size();
    while (end > start &&
           std::isspace(static_cast<unsigned char>(input[end - 1])) != 0) {
        --end;
    }
    return input.substr(start, end - start);
}

std::optional<std::string> readNonEmptyLine(const std::string& prompt) {
    while (true) {
        std::cout << prompt;
        std::string line;
        if (!std::getline(std::cin, line)) {
            return std::nullopt;
        }
        std::string trimmed = trimCopy(line);
        if (!trimmed.empty()) {
            return trimmed;
        }
        std::cout << "Error: Input cannot be empty. Please try again.\n";
    }
}

std::optional<int> readInt(const std::string& prompt) {
    while (true) {
        std::cout << prompt;
        std::string line;
        if (!std::getline(std::cin, line)) {
            return std::nullopt;
        }
        std::string trimmed = trimCopy(line);
        if (trimmed.empty()) {
            std::cout << "Error: Please enter a valid integer.\n";
            continue;
        }
        try {
            std::size_t pos = 0;
            const int value = std::stoi(trimmed, &pos);
            if (pos == trimmed.size()) {
                return value;
            }
        } catch (...) {
        }
        std::cout << "Error: Invalid integer input. Please try again.\n";
    }
}

void printUsage(const char* prog) {
    std::cout << "Usage: " << prog << " [--demo] [--supply-csv <path>] [--help]\n"
              << "  --demo               Run deterministic non-interactive 4-department showcase\n"
              << "  --supply-csv <path>  Optional CSV path for demo persistence round-trip\n"
              << "  --help               Display this help message\n";
}

int runDemo(const std::string& csv_path) {
    std::cout << "================================================================\n";
    std::cout << "  Hospital Patient Care Management System (C++17 Demo Showcase)\n";
    std::cout << "================================================================\n\n";

    // 1. Patient Admission Clerk (FIFO Queue)
    std::cout << "[1/4] Patient Admission Clerk — FIFO Linked Queue\n";
    hospital::PatientQueue patients;
    patients.admit("p101", "Amina Rahman", "Dehydration");
    patients.admit("P102", "Daniel Tan", "Radial Fracture");
    patients.admit("P103", "Priya Nair", "Acute Asthma");
    const hospital::PatientStatus dup_pat = patients.admit("P102", "Duplicate", "Test");
    std::cout << "  Duplicate check (P102): " << hospital::toString(dup_pat) << '\n';
    if (const auto discharged = patients.discharge()) {
        std::cout << "  Discharged (FIFO head): " << discharged->full_id
                  << " | " << discharged->name << " (" << discharged->condition << ")\n";
    }
    std::cout << "  Remaining patients in queue (" << patients.size() << "):\n";
    for (const auto& p : patients.snapshot()) {
        std::cout << "    - " << p.full_id << " | " << p.name << " | " << p.condition << '\n';
    }
    std::cout << '\n';

    // 2. Medical Supply Manager (Featured Module: LIFO Stack + Alerts + CSV Persistence)
    std::cout << "[2/4] Medical Supply Manager (Featured) — LIFO Inventory Stack\n";
    hospital::SupplyStack supplies(hospital::SupplyStack::kDefaultCapacity, 15);
    supplies.push("Surgical Gloves, Box", 40, "b201", "2026-08-15");
    supplies.push("Sterile Bandages 4\"x4\"", 12, "B202", "2025-12-05");
    supplies.push("Saline IV Pack 500ml", 8, "B203", "2025-11-10");
    supplies.push("Epinephrine Auto-Injector", 25, "B204", "2026-03-01");

    const hospital::SupplyStatus dup_batch =
        supplies.push("N95 Respirators", 50, "B202", "2027-01-01");
    std::cout << "  Duplicate batch check (B202): " << hospital::toString(dup_batch) << '\n';

    const auto alerts = supplies.checkAlerts("2025-11-20", 30);
    std::cout << "  Active alerts as of 2025-11-20 (" << alerts.size() << "):\n";
    for (const auto& alert : alerts) {
        std::cout << "    [" << hospital::toString(alert.severity) << "] "
                  << alert.batch_id << " (" << alert.type << "): " << alert.detail << '\n';
    }

    const hospital::SupplyStatus saved = supplies.saveToCsv(csv_path);
    std::cout << "  CSV export (" << csv_path << "): " << hospital::toString(saved) << '\n';

    hospital::SupplyStack restored;
    const hospital::SupplyStatus loaded = restored.loadFromCsv(csv_path);
    std::cout << "  CSV reload parity: " << hospital::toString(loaded)
              << " (" << restored.size() << " batches, " << restored.totalUnits() << " total units)\n";

    if (const auto used = restored.pop()) {
        std::cout << "  Consumed LIFO top batch: " << used->batch_id
                  << " | " << used->type << " | Qty: " << used->quantity << '\n';
    }
    std::cout << "  Remaining stack (Top -> Bottom):\n";
    for (const auto& item : restored.snapshot()) {
        std::cout << "    - " << item.batch_id << " | " << item.type
                  << " | Qty: " << item.quantity << " | Exp: " << item.expiry_date << '\n';
    }
    std::cout << '\n';

    // 3. Emergency Department Officer (Priority Triage Queue)
    std::cout << "[3/4] Emergency Department Officer — Priority Triage Queue\n";
    hospital::PriorityEmergency triage;
    triage.logCase("Farah Lim", "Sprained Ankle", 4);
    triage.logCase("Wei Jie", "Cardiac Arrest", 1);
    triage.logCase("Siti Aminah", "Severe Trauma", 1);
    triage.logCase("Marcus Lee", "High Fever", 3);
    std::cout << "  Triage order (ESI 1=Critical -> 5=Minor, FIFO tie-break):\n";
    while (!triage.empty()) {
        const auto next_case = triage.processCritical();
        if (next_case.has_value()) {
            std::cout << "    - [P" << next_case->priority << " | Seq #" << next_case->sequence_id
                      << "] " << next_case->patient_name << " — " << next_case->emergency_type << '\n';
        }
    }
    std::cout << '\n';

    // 4. Ambulance Dispatcher (Circular Queue)
    std::cout << "[4/4] Ambulance Dispatcher — Circular Shift-Rotation Queue\n";
    hospital::CircularAmbulance fleet;
    fleet.registerAmbulance("a001");
    fleet.registerAmbulance("A002");
    fleet.registerAmbulance("A003");
    std::cout << "  Initial ring: " << fleet.formatRotationRing() << '\n';
    for (int step = 1; step <= 3; ++step) {
        const auto active = fleet.rotateShift();
        std::cout << "  After rotation #" << step << " (Active: "
                  << active.value_or("none") << "): " << fleet.formatRotationRing() << '\n';
    }

    std::cout << "\nDemo completed cleanly.\n";
    return 0;
}

void runPatientMenu(hospital::PatientQueue& queue) {
    while (true) {
        std::cout << "\n========== Patient Admission Clerk (FIFO) ==========\n"
                  << "1. Admit Patient\n"
                  << "2. Discharge Next Patient\n"
                  << "3. View Queue (" << queue.size() << ")\n"
                  << "0. Back\n";
        const auto choice = readInt("> ");
        if (!choice.has_value() || *choice == 0) {
            return;
        }
        switch (*choice) {
            case 1: {
                const auto id = readNonEmptyLine("Enter Patient ID (PXXX): ");
                if (!id) return;
                const auto name = readNonEmptyLine("Enter Patient Name: ");
                if (!name) return;
                const auto cond = readNonEmptyLine("Enter Condition: ");
                if (!cond) return;
                const hospital::PatientStatus st = queue.admit(*id, *name, *cond);
                std::cout << "Result: " << hospital::toString(st)
                          << " (Queue size: " << queue.size() << ")\n";
                break;
            }
            case 2: {
                const auto discharged = queue.discharge();
                if (!discharged) {
                    std::cout << "No patients waiting in queue.\n";
                } else {
                    std::cout << "Discharged: " << discharged->full_id
                              << " | " << discharged->name
                              << " (" << discharged->condition << ")\n";
                }
                break;
            }
            case 3: {
                const auto items = queue.snapshot();
                if (items.empty()) {
                    std::cout << "Patient queue is empty.\n";
                } else {
                    for (const auto& p : items) {
                        std::cout << "  " << p.full_id << " | " << p.name
                                  << " | " << p.condition << '\n';
                    }
                }
                break;
            }
            default:
                std::cout << "Invalid choice.\n";
                break;
        }
    }
}

void runSupplyMenu(hospital::SupplyStack& stack) {
    while (true) {
        std::cout << "\n========== Medical Supply Manager (LIFO) ==========\n"
                  << "1. Push New Supply Batch\n"
                  << "2. Consume Top Supply Batch (LIFO)\n"
                  << "3. View Inventory Stack (" << stack.size() << " batches)\n"
                  << "4. Check Low-Stock & Expiry Alerts\n"
                  << "5. Save Inventory to CSV\n"
                  << "6. Load Inventory from CSV\n"
                  << "0. Back\n";
        const auto choice = readInt("> ");
        if (!choice.has_value() || *choice == 0) {
            return;
        }
        switch (*choice) {
            case 1: {
                const auto type = readNonEmptyLine("Enter Supply Type: ");
                if (!type) return;
                const auto qty = readInt("Enter Quantity (> 0): ");
                if (!qty) return;
                const auto batch = readNonEmptyLine("Enter Batch ID (BXXX): ");
                if (!batch) return;
                const auto expiry = readNonEmptyLine("Enter Expiry Date (YYYY-MM-DD): ");
                if (!expiry) return;
                const hospital::SupplyStatus st = stack.push(*type, *qty, *batch, *expiry);
                std::cout << "Result: " << hospital::toString(st)
                          << " (Batches: " << stack.size() << ")\n";
                break;
            }
            case 2: {
                const auto consumed = stack.pop();
                if (!consumed) {
                    std::cout << "No supplies available in stack.\n";
                } else {
                    std::cout << "Consumed: " << consumed->batch_id
                              << " | " << consumed->type
                              << " | Qty: " << consumed->quantity
                              << " | Exp: " << consumed->expiry_date << '\n';
                }
                break;
            }
            case 3: {
                const auto items = stack.snapshot();
                if (items.empty()) {
                    std::cout << "Supply stack is empty.\n";
                } else {
                    for (const auto& s : items) {
                        std::cout << "  " << s.batch_id << " | " << s.type
                                  << " | Qty: " << s.quantity
                                  << " | Exp: " << s.expiry_date << '\n';
                    }
                }
                break;
            }
            case 4: {
                const auto ref_date = readNonEmptyLine("Enter Reference Date (YYYY-MM-DD): ");
                if (!ref_date) return;
                const auto alerts = stack.checkAlerts(*ref_date, 30);
                if (alerts.empty()) {
                    std::cout << "No low-stock or expiry alerts.\n";
                } else {
                    for (const auto& a : alerts) {
                        std::cout << "  [" << hospital::toString(a.severity) << "] "
                                  << a.batch_id << " (" << a.type << "): " << a.detail << '\n';
                    }
                }
                break;
            }
            case 5: {
                const auto path = readNonEmptyLine("Enter CSV output path: ");
                if (!path) return;
                std::cout << "Save result: " << hospital::toString(stack.saveToCsv(*path)) << '\n';
                break;
            }
            case 6: {
                const auto path = readNonEmptyLine("Enter CSV input path: ");
                if (!path) return;
                std::cout << "Load result: " << hospital::toString(stack.loadFromCsv(*path)) << '\n';
                break;
            }
            default:
                std::cout << "Invalid choice.\n";
                break;
        }
    }
}

void runEmergencyMenu(hospital::PriorityEmergency& triage) {
    while (true) {
        std::cout << "\n========== Emergency Department Officer (Priority) ==========\n"
                  << "1. Log Emergency Case\n"
                  << "2. Process Most Critical Case\n"
                  << "3. View Pending Cases (" << triage.size() << ")\n"
                  << "0. Back\n";
        const auto choice = readInt("> ");
        if (!choice.has_value() || *choice == 0) {
            return;
        }
        switch (*choice) {
            case 1: {
                const auto name = readNonEmptyLine("Enter Patient Name: ");
                if (!name) return;
                const auto type = readNonEmptyLine("Enter Emergency Type: ");
                if (!type) return;
                const auto priority = readInt("Enter Priority (1 = Critical, 5 = Minor): ");
                if (!priority) return;
                const hospital::EmergencyStatus st = triage.logCase(*name, *type, *priority);
                std::cout << "Result: " << hospital::toString(st)
                          << " (Pending: " << triage.size() << ")\n";
                break;
            }
            case 2: {
                const auto top = triage.processCritical();
                if (!top) {
                    std::cout << "No pending emergency cases.\n";
                } else {
                    std::cout << "Processing [P" << top->priority << " | Seq #" << top->sequence_id
                              << "]: " << top->patient_name << " — " << top->emergency_type << '\n';
                }
                break;
            }
            case 3: {
                const auto cases = triage.snapshot();
                if (cases.empty()) {
                    std::cout << "No pending emergency cases.\n";
                } else {
                    for (const auto& c : cases) {
                        std::cout << "  [P" << c.priority << " | Seq #" << c.sequence_id << "] "
                                  << c.patient_name << " | " << c.emergency_type << '\n';
                    }
                }
                break;
            }
            default:
                std::cout << "Invalid choice.\n";
                break;
        }
    }
}

void runAmbulanceMenu(hospital::CircularAmbulance& fleet) {
    while (true) {
        std::cout << "\n========== Ambulance Dispatcher (Circular Queue) ==========\n"
                  << "1. Register Ambulance\n"
                  << "2. Rotate Shift\n"
                  << "3. Display Schedule (" << fleet.size() << " units)\n"
                  << "4. Remove Ambulance\n"
                  << "0. Back\n";
        const auto choice = readInt("> ");
        if (!choice.has_value() || *choice == 0) {
            return;
        }
        switch (*choice) {
            case 1: {
                const auto id = readNonEmptyLine("Enter Ambulance ID (AXXX): ");
                if (!id) return;
                const hospital::AmbulanceStatus st = fleet.registerAmbulance(*id);
                std::cout << "Result: " << hospital::toString(st)
                          << " (Fleet: " << fleet.size() << ")\n";
                break;
            }
            case 2: {
                const auto active = fleet.rotateShift();
                if (!active) {
                    std::cout << "No ambulances registered.\n";
                } else {
                    std::cout << "Rotated shift -> Active unit: " << *active
                              << "\nSchedule: " << fleet.formatRotationRing() << '\n';
                }
                break;
            }
            case 3:
                std::cout << "Schedule: " << fleet.formatRotationRing() << '\n';
                break;
            case 4: {
                const auto id = readNonEmptyLine("Enter Ambulance ID to remove (AXXX): ");
                if (!id) return;
                std::cout << "Result: " << hospital::toString(fleet.removeAmbulance(*id)) << '\n';
                break;
            }
            default:
                std::cout << "Invalid choice.\n";
                break;
        }
    }
}

}  // namespace

int main(int argc, char* argv[]) {
    bool demo_mode = false;
    std::string supply_csv = "/tmp/hospital_supply_demo.csv";

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--demo") {
            demo_mode = true;
        } else if (arg == "--supply-csv" && i + 1 < argc) {
            supply_csv = argv[++i];
        } else if (arg == "--help" || arg == "-h") {
            printUsage(argv[0]);
            return 0;
        } else {
            std::cerr << "Unknown argument: " << arg << '\n';
            printUsage(argv[0]);
            return 1;
        }
    }

    if (demo_mode) {
        return runDemo(supply_csv);
    }

    // Persistent session-scoped state across all four hospital departments.
    hospital::PatientQueue patients;
    hospital::SupplyStack supplies;
    hospital::PriorityEmergency triage;
    hospital::CircularAmbulance fleet;

    while (true) {
        std::cout << "\n===== HOSPITAL PATIENT CARE MANAGEMENT SYSTEM (C++17) =====\n"
                  << "1. Patient Admission Clerk   (Waiting: " << patients.size() << ")\n"
                  << "2. Medical Supply Manager    (Batches: " << supplies.size() << ")\n"
                  << "3. Emergency Department      (Pending: " << triage.size() << ")\n"
                  << "4. Ambulance Dispatcher      (Units:   " << fleet.size() << ")\n"
                  << "0. Exit\n";
        const auto choice = readInt("Enter your choice: ");
        if (!choice.has_value() || *choice == 0) {
            std::cout << "Exiting system cleanly.\n";
            break;
        }
        switch (*choice) {
            case 1:
                runPatientMenu(patients);
                break;
            case 2:
                runSupplyMenu(supplies);
                break;
            case 3:
                runEmergencyMenu(triage);
                break;
            case 4:
                runAmbulanceMenu(fleet);
                break;
            default:
                std::cout << "Invalid choice. Please try again.\n";
                break;
        }
    }

    return 0;
}
