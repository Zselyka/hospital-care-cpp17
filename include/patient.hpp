#ifndef HOSPITAL_PATIENT_HPP
#define HOSPITAL_PATIENT_HPP

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace hospital {

struct PatientRecord {
    int numeric_id = 0;
    std::string full_id;
    std::string name;
    std::string condition;
};

enum class PatientStatus {
    Ok,
    InvalidIdFormat,
    InvalidInput,
    DuplicateId,
    CapacityExceeded
};

const char* toString(PatientStatus status) noexcept;

class PatientQueue {
public:
    static constexpr std::size_t kDefaultCapacity = 1000;

    explicit PatientQueue(std::size_t max_capacity = kDefaultCapacity) noexcept;
    ~PatientQueue() noexcept;

    PatientQueue(const PatientQueue&) = delete;
    PatientQueue& operator=(const PatientQueue&) = delete;

    PatientQueue(PatientQueue&& other) noexcept;
    PatientQueue& operator=(PatientQueue&& other) noexcept;

    static std::string normalizeId(const std::string& raw_id);
    static bool isValidPatientId(const std::string& normalized_id) noexcept;

    PatientStatus admit(const std::string& raw_id,
                        const std::string& name,
                        const std::string& condition);
    std::optional<PatientRecord> discharge() noexcept;
    std::optional<PatientRecord> peek() const;

    bool containsId(const std::string& raw_id) const;
    std::vector<PatientRecord> snapshot() const;

    std::size_t size() const noexcept { return size_; }
    std::size_t capacity() const noexcept { return max_capacity_; }
    bool empty() const noexcept { return size_ == 0; }
    bool isFull() const noexcept { return size_ >= max_capacity_; }

    void clear() noexcept;

private:
    struct Node {
        PatientRecord record;
        Node* next;
    };

    Node* front_;
    Node* rear_;
    std::size_t size_;
    std::size_t max_capacity_;
};

}  // namespace hospital

#endif  // HOSPITAL_PATIENT_HPP
