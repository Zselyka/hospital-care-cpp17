#include "ambulance.hpp"
#include "emergency.hpp"
#include "patient.hpp"
#include "supply.hpp"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace {

int g_assertions = 0;

void require(bool condition, const char* expr, int line) {
    ++g_assertions;
    if (!condition) {
        std::cerr << "[FAIL] Line " << line << ": assertion failed: " << expr << '\n';
        std::exit(1);
    }
}

#define CHECK(cond) require((cond), #cond, __LINE__)

std::string tempPath(const std::string& filename) {
    const char* tmp = std::getenv("TMPDIR");
    std::string dir = (tmp != nullptr && tmp[0] != '\0') ? std::string(tmp) : std::string("/tmp");
    if (!dir.empty() && dir.back() != '/') {
        dir.push_back('/');
    }
    return dir + filename;
}

void testPatientQueueFifoAndValidation() {
    hospital::PatientQueue queue(3);
    CHECK(queue.empty());
    CHECK(queue.size() == 0);
    CHECK(!queue.discharge().has_value());

    // ID format & input validation
    CHECK(queue.admit("X001", "Alice", "Flu") == hospital::PatientStatus::InvalidIdFormat);
    CHECK(queue.admit("P12", "Alice", "Flu") == hospital::PatientStatus::InvalidIdFormat);
    CHECK(queue.admit("P12A", "Alice", "Flu") == hospital::PatientStatus::InvalidIdFormat);
    CHECK(queue.admit("P001", "   ", "Flu") == hospital::PatientStatus::InvalidInput);
    CHECK(queue.admit("P001", "Alice", "") == hospital::PatientStatus::InvalidInput);

    // Case normalization & strict FIFO enqueue
    CHECK(queue.admit(" p001 ", "Alice", "Fever") == hospital::PatientStatus::Ok);
    CHECK(queue.admit("P002", "Bob", "Fracture") == hospital::PatientStatus::Ok);
    CHECK(queue.admit("p001", "Duplicate Alice", "Cold") == hospital::PatientStatus::DuplicateId);
    CHECK(queue.admit("P003", "Charlie", "Asthma") == hospital::PatientStatus::Ok);
    CHECK(queue.isFull());
    CHECK(queue.admit("P004", "Dana", "Sprain") == hospital::PatientStatus::CapacityExceeded);

    // Rule-of-Five move safety
    hospital::PatientQueue moved_queue(std::move(queue));
    CHECK(queue.empty());
    CHECK(moved_queue.size() == 3);
    CHECK(moved_queue.containsId("p002"));

    // Strict FIFO discharge order
    const auto first = moved_queue.discharge();
    CHECK(first.has_value() && first->full_id == "P001" && first->numeric_id == 1);
    const auto second = moved_queue.discharge();
    CHECK(second.has_value() && second->full_id == "P002" && second->numeric_id == 2);
    const auto third = moved_queue.discharge();
    CHECK(third.has_value() && third->full_id == "P003" && third->numeric_id == 3);
    CHECK(moved_queue.empty());
    CHECK(!moved_queue.discharge().has_value());
}

void testSupplyStackLifoAlertsAndOverflow() {
    hospital::SupplyStack stack(3, 15);
    CHECK(stack.empty());
    CHECK(!stack.pop().has_value());

    // Validation checks
    CHECK(stack.push("", 10, "B001", "2026-01-01") == hospital::SupplyStatus::InvalidInput);
    CHECK(stack.push("Gauze", 0, "B001", "2026-01-01") == hospital::SupplyStatus::InvalidQuantity);
    CHECK(stack.push("Gauze", -5, "B001", "2026-01-01") == hospital::SupplyStatus::InvalidQuantity);
    CHECK(stack.push("Gauze", 10, "A001", "2026-01-01") == hospital::SupplyStatus::InvalidBatchId);
    CHECK(stack.push("Gauze", 10, "B001", "2025-02-29") == hospital::SupplyStatus::InvalidExpiryDate);
    CHECK(hospital::SupplyStack::isValidIsoDate("2024-02-29"));  // Leap year valid

    // LIFO push + duplicate + overflow
    CHECK(stack.push("Surgical Gloves", 50, "b101", "2026-09-01") == hospital::SupplyStatus::Ok);
    CHECK(stack.push("Saline IV", 10, "B102", "2025-11-10") == hospital::SupplyStatus::Ok);
    CHECK(stack.push("Duplicate", 20, "B101", "2026-10-01") == hospital::SupplyStatus::DuplicateBatch);
    CHECK(stack.push("Sterile Bandages", 15, "B103", "2025-12-01") == hospital::SupplyStatus::Ok);
    CHECK(stack.isFull());
    CHECK(stack.push("Overflow Batch", 5, "B104", "2026-12-01") == hospital::SupplyStatus::CapacityExceeded);
    CHECK(stack.totalUnits() == 75);

    // Low-stock and expiry alerts as of 2025-11-20 (window = 30 days)
    const auto low = stack.lowStockItems();
    CHECK(low.size() == 2);  // B103 (15 <= 15) and B102 (10 <= 15)

    const auto alerts = stack.checkAlerts("2025-11-20", 30);
    int low_count = 0;
    int expired_count = 0;
    int expiring_count = 0;
    for (const auto& a : alerts) {
        if (a.severity == hospital::AlertSeverity::LowStock) ++low_count;
        if (a.severity == hospital::AlertSeverity::Expired) ++expired_count;
        if (a.severity == hospital::AlertSeverity::ExpiringSoon) ++expiring_count;
    }
    CHECK(low_count == 2);       // B103, B102
    CHECK(expired_count == 1);   // B102 (2025-11-10 < 2025-11-20)
    CHECK(expiring_count == 1);  // B103 (2025-12-01 within 30 days)

    // Move assignment safety
    hospital::SupplyStack moved;
    moved = std::move(stack);
    CHECK(stack.empty());
    CHECK(moved.size() == 3);

    // Strict LIFO consumption order: B103 -> B102 -> B101
    const auto pop1 = moved.pop();
    CHECK(pop1.has_value() && pop1->batch_id == "B103");
    const auto pop2 = moved.pop();
    CHECK(pop2.has_value() && pop2->batch_id == "B102");
    const auto pop3 = moved.pop();
    CHECK(pop3.has_value() && pop3->batch_id == "B101");
    CHECK(moved.empty());
}

void testSupplyStackCsvPersistence() {
    const std::string csv_file = tempPath("hospital_care_test_supplies.csv");
    const std::string bad_file = tempPath("hospital_care_test_bad.csv");

    hospital::SupplyStack original(10, 10);
    CHECK(original.push("Gauze, 4\"x4\" Sterile", 20, "B301", "2026-04-01") == hospital::SupplyStatus::Ok);
    CHECK(original.push("Alcohol Swabs", 100, "B302", "2027-01-15") == hospital::SupplyStatus::Ok);
    CHECK(original.push("Syringe, 5ml", 8, "B303", "2025-12-10") == hospital::SupplyStatus::Ok);

    CHECK(original.saveToCsv(csv_file) == hospital::SupplyStatus::Ok);

    hospital::SupplyStack reloaded(10, 10);
    CHECK(reloaded.loadFromCsv(csv_file) == hospital::SupplyStatus::Ok);
    CHECK(reloaded.size() == 3);

    // Verify exact LIFO top-to-bottom order preserved across CSV round-trip
    const auto snap = reloaded.snapshot();
    CHECK(snap.size() == 3);
    CHECK(snap[0].batch_id == "B303" && snap[0].type == "Syringe, 5ml" && snap[0].quantity == 8);
    CHECK(snap[1].batch_id == "B302" && snap[1].type == "Alcohol Swabs" && snap[1].quantity == 100);
    CHECK(snap[2].batch_id == "B301" && snap[2].type == "Gauze, 4\"x4\" Sterile" && snap[2].quantity == 20);

    // Verify atomic rollback when loading a corrupted CSV
    {
        std::ofstream bad(bad_file);
        bad << "batch_id,type,quantity,expiry_date\n";
        bad << "B999,Valid Item,10,2026-01-01\n";
        bad << "INVALID_BATCH,Broken,not_a_number,bad-date\n";
    }
    CHECK(reloaded.loadFromCsv(bad_file) != hospital::SupplyStatus::Ok);
    CHECK(reloaded.size() == 3);  // Unchanged on error
    CHECK(reloaded.peek().has_value() && reloaded.peek()->batch_id == "B303");

    (void)std::remove(csv_file.c_str());
    (void)std::remove(bad_file.c_str());
}

void testEmergencyPriorityAndTieBreaking() {
    hospital::PriorityEmergency triage(5);
    CHECK(triage.empty());
    CHECK(!triage.processCritical().has_value());

    // Bounds & validation checks
    CHECK(triage.logCase("", "Stroke", 1) == hospital::EmergencyStatus::InvalidInput);
    CHECK(triage.logCase("Alice", "", 1) == hospital::EmergencyStatus::InvalidInput);
    CHECK(triage.logCase("Alice", "Stroke", 0) == hospital::EmergencyStatus::InvalidPriority);
    CHECK(triage.logCase("Alice", "Stroke", 6) == hospital::EmergencyStatus::InvalidPriority);

    // Interleaved priorities including rapid back-to-back equal-priority cases
    CHECK(triage.logCase("Patient Minor", "Sprain", 5) == hospital::EmergencyStatus::Ok);
    CHECK(triage.logCase("Patient Crit-1", "Cardiac Arrest", 1) == hospital::EmergencyStatus::Ok);
    CHECK(triage.logCase("Patient Mod-1", "Asthma", 3) == hospital::EmergencyStatus::Ok);
    CHECK(triage.logCase("Patient Crit-2", "Trauma", 1) == hospital::EmergencyStatus::Ok);
    CHECK(triage.logCase("patient crit-1", "cardiac arrest", 1) == hospital::EmergencyStatus::DuplicateCase);
    CHECK(triage.logCase("Patient Mod-2", "High Fever", 3) == hospital::EmergencyStatus::Ok);
    CHECK(triage.isFull());
    CHECK(triage.logCase("Overflow", "Burn", 2) == hospital::EmergencyStatus::CapacityExceeded);

    // Move semantics
    hospital::PriorityEmergency moved(std::move(triage));
    CHECK(triage.empty());
    CHECK(moved.size() == 5);

    // Verify strict priority order AND deterministic FIFO tie-breaking for equal priorities
    const auto c1 = moved.processCritical();
    const auto c2 = moved.processCritical();
    const auto c3 = moved.processCritical();
    const auto c4 = moved.processCritical();
    const auto c5 = moved.processCritical();

    CHECK(c1.has_value() && c1->patient_name == "Patient Crit-1" && c1->priority == 1);
    CHECK(c2.has_value() && c2->patient_name == "Patient Crit-2" && c2->priority == 1);
    CHECK(c1->sequence_id < c2->sequence_id);
    CHECK(c3.has_value() && c3->patient_name == "Patient Mod-1" && c3->priority == 3);
    CHECK(c4.has_value() && c4->patient_name == "Patient Mod-2" && c4->priority == 3);
    CHECK(c3->sequence_id < c4->sequence_id);
    CHECK(c5.has_value() && c5->patient_name == "Patient Minor" && c5->priority == 5);
    CHECK(moved.empty());
}

void testCircularAmbulanceWrapAround() {
    hospital::CircularAmbulance fleet(3);
    CHECK(fleet.empty());
    CHECK(!fleet.rotateShift().has_value());
    CHECK(!fleet.activeUnit().has_value());

    // ID validation
    CHECK(fleet.registerAmbulance("B001") == hospital::AmbulanceStatus::InvalidIdFormat);
    CHECK(fleet.registerAmbulance("A12") == hospital::AmbulanceStatus::InvalidIdFormat);

    // Single-node circular self-loop
    CHECK(fleet.registerAmbulance("a001") == hospital::AmbulanceStatus::Ok);
    CHECK(fleet.activeUnit().value_or("") == "A001");
    CHECK(fleet.rotateShift().value_or("") == "A001");
    CHECK(fleet.formatRotationRing() == "A001 -> A001");

    // Multi-node registration + duplicate + capacity guard
    CHECK(fleet.registerAmbulance("A002") == hospital::AmbulanceStatus::Ok);
    CHECK(fleet.registerAmbulance("A001") == hospital::AmbulanceStatus::DuplicateId);
    CHECK(fleet.registerAmbulance("A003") == hospital::AmbulanceStatus::Ok);
    CHECK(fleet.isFull());
    CHECK(fleet.registerAmbulance("A004") == hospital::AmbulanceStatus::CapacityExceeded);
    CHECK(fleet.formatRotationRing() == "A001 -> A002 -> A003 -> A001");

    // Full wrap-around rotation across N + 1 shifts
    CHECK(fleet.rotateShift().value_or("") == "A002");
    CHECK(fleet.formatRotationRing() == "A002 -> A003 -> A001 -> A002");
    CHECK(fleet.rotateShift().value_or("") == "A003");
    CHECK(fleet.rotateShift().value_or("") == "A001");  // Back to start
    CHECK(fleet.rotateShift().value_or("") == "A002");  // Wrapped again

    // Move semantics
    hospital::CircularAmbulance moved(std::move(fleet));
    CHECK(fleet.empty());
    CHECK(moved.size() == 3);

    // Circular node removal edge cases: active front, middle, rear, sole node
    CHECK(moved.removeAmbulance("A999") == hospital::AmbulanceStatus::NotFound);
    CHECK(moved.registerAmbulance("A004") == hospital::AmbulanceStatus::CapacityExceeded);
    CHECK(moved.removeAmbulance("A002") == hospital::AmbulanceStatus::Ok);  // Active front
    CHECK(moved.scheduleOrder() == std::vector<std::string>({"A003", "A001"}));
    CHECK(moved.registerAmbulance("A004") == hospital::AmbulanceStatus::Ok);
    CHECK(moved.scheduleOrder() == std::vector<std::string>({"A003", "A001", "A004"}));
    CHECK(moved.removeAmbulance("A001") == hospital::AmbulanceStatus::Ok);  // Middle
    CHECK(moved.scheduleOrder() == std::vector<std::string>({"A003", "A004"}));
    CHECK(moved.removeAmbulance("A004") == hospital::AmbulanceStatus::Ok);  // Rear
    CHECK(moved.scheduleOrder() == std::vector<std::string>({"A003"}));
    CHECK(moved.removeAmbulance("A003") == hospital::AmbulanceStatus::Ok);  // Sole node
    CHECK(moved.empty());
    CHECK(!moved.activeUnit().has_value());
}

}  // namespace

int main() {
    testPatientQueueFifoAndValidation();
    testSupplyStackLifoAlertsAndOverflow();
    testSupplyStackCsvPersistence();
    testEmergencyPriorityAndTieBreaking();
    testCircularAmbulanceWrapAround();

    std::cout << "[PASS] All 5 hospital data-structure suites passed ("
              << g_assertions << " assertions).\n";
    return 0;
}
