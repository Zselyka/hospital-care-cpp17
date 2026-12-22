#ifndef HOSPITAL_AMBULANCE_HPP
#define HOSPITAL_AMBULANCE_HPP

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace hospital {

enum class AmbulanceStatus {
    Ok,
    InvalidIdFormat,
    DuplicateId,
    NotFound,
    CapacityExceeded
};

const char* toString(AmbulanceStatus status) noexcept;

// Circular singly-linked queue backed by a single rear_ pointer (rear_->next is active front).
class CircularAmbulance {
public:
    static constexpr std::size_t kDefaultCapacity = 100;

    explicit CircularAmbulance(std::size_t max_capacity = kDefaultCapacity) noexcept;
    ~CircularAmbulance() noexcept;

    CircularAmbulance(const CircularAmbulance&) = delete;
    CircularAmbulance& operator=(const CircularAmbulance&) = delete;

    CircularAmbulance(CircularAmbulance&& other) noexcept;
    CircularAmbulance& operator=(CircularAmbulance&& other) noexcept;

    static std::string normalizeId(const std::string& raw_id);
    static bool isValidAmbulanceId(const std::string& normalized_id) noexcept;

    AmbulanceStatus registerAmbulance(const std::string& raw_id);
    AmbulanceStatus removeAmbulance(const std::string& raw_id);
    std::optional<std::string> rotateShift();
    std::optional<std::string> activeUnit() const;

    bool containsId(const std::string& raw_id) const;
    std::vector<std::string> scheduleOrder() const;
    std::string formatRotationRing() const;

    std::size_t size() const noexcept { return size_; }
    std::size_t capacity() const noexcept { return max_capacity_; }
    bool empty() const noexcept { return size_ == 0; }
    bool isFull() const noexcept { return size_ >= max_capacity_; }

    void clear() noexcept;

private:
    struct Node {
        std::string id;
        Node* next;
    };

    Node* rear_;
    std::size_t size_;
    std::size_t max_capacity_;
};

}  // namespace hospital

#endif  // HOSPITAL_AMBULANCE_HPP
