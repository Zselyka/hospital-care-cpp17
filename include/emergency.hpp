#ifndef HOSPITAL_EMERGENCY_HPP
#define HOSPITAL_EMERGENCY_HPP

#include <cstddef>
#include <cstdint>
#include <ctime>
#include <optional>
#include <string>
#include <vector>

namespace hospital {

// Clinical Emergency Severity Index (ESI): 1 = Critical (highest urgency) .. 5 = Minor.
struct EmergencyCase {
    std::string patient_name;
    std::string emergency_type;
    int priority = 5;
    std::uint64_t sequence_id = 0;  // Monotonic arrival ticket for deterministic FIFO tie-breaking
    std::time_t logged_at = 0;
};

enum class EmergencyStatus {
    Ok,
    InvalidInput,
    InvalidPriority,
    DuplicateCase,
    CapacityExceeded
};

const char* toString(EmergencyStatus status) noexcept;

class PriorityEmergency {
public:
    static constexpr int kHighestPriority = 1;
    static constexpr int kLowestPriority = 5;
    static constexpr std::size_t kDefaultCapacity = 500;

    explicit PriorityEmergency(std::size_t max_capacity = kDefaultCapacity) noexcept;
    ~PriorityEmergency() noexcept;

    PriorityEmergency(const PriorityEmergency&) = delete;
    PriorityEmergency& operator=(const PriorityEmergency&) = delete;

    PriorityEmergency(PriorityEmergency&& other) noexcept;
    PriorityEmergency& operator=(PriorityEmergency&& other) noexcept;

    EmergencyStatus logCase(const std::string& patient_name,
                            const std::string& emergency_type,
                            int priority);
    std::optional<EmergencyCase> processCritical() noexcept;
    std::optional<EmergencyCase> peekCritical() const;

    bool containsCase(const std::string& patient_name,
                      const std::string& emergency_type) const;
    std::vector<EmergencyCase> snapshot() const;

    std::size_t size() const noexcept { return size_; }
    std::size_t capacity() const noexcept { return max_capacity_; }
    bool empty() const noexcept { return size_ == 0; }
    bool isFull() const noexcept { return size_ >= max_capacity_; }

    void clear() noexcept;

private:
    struct Node {
        EmergencyCase data;
        Node* next;
    };

    Node* head_;
    std::size_t size_;
    std::size_t max_capacity_;
    std::uint64_t next_sequence_;
};

}  // namespace hospital

#endif  // HOSPITAL_EMERGENCY_HPP
