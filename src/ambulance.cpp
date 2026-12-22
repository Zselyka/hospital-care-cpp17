#include "ambulance.hpp"

#include <cctype>
#include <sstream>

namespace hospital {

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

}  // namespace

const char* toString(AmbulanceStatus status) noexcept {
    switch (status) {
        case AmbulanceStatus::Ok:
            return "OK";
        case AmbulanceStatus::InvalidIdFormat:
            return "Invalid ambulance ID format (expected AXXX)";
        case AmbulanceStatus::DuplicateId:
            return "Duplicate ambulance ID already registered";
        case AmbulanceStatus::NotFound:
            return "Ambulance ID not found in rotation schedule";
        case AmbulanceStatus::CapacityExceeded:
            return "Ambulance dispatch ring has reached capacity";
    }
    return "Unknown ambulance status";
}

CircularAmbulance::CircularAmbulance(std::size_t max_capacity) noexcept
    : rear_(nullptr),
      size_(0),
      max_capacity_(max_capacity) {}

CircularAmbulance::~CircularAmbulance() noexcept {
    clear();
}

CircularAmbulance::CircularAmbulance(CircularAmbulance&& other) noexcept
    : rear_(other.rear_),
      size_(other.size_),
      max_capacity_(other.max_capacity_) {
    other.rear_ = nullptr;
    other.size_ = 0;
}

CircularAmbulance& CircularAmbulance::operator=(CircularAmbulance&& other) noexcept {
    if (this != &other) {
        clear();
        rear_ = other.rear_;
        size_ = other.size_;
        max_capacity_ = other.max_capacity_;
        other.rear_ = nullptr;
        other.size_ = 0;
    }
    return *this;
}

std::string CircularAmbulance::normalizeId(const std::string& raw_id) {
    std::string normalized = trimCopy(raw_id);
    for (char& ch : normalized) {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    return normalized;
}

bool CircularAmbulance::isValidAmbulanceId(const std::string& normalized_id) noexcept {
    if (normalized_id.size() != 4 || normalized_id[0] != 'A') {
        return false;
    }
    return std::isdigit(static_cast<unsigned char>(normalized_id[1])) != 0 &&
           std::isdigit(static_cast<unsigned char>(normalized_id[2])) != 0 &&
           std::isdigit(static_cast<unsigned char>(normalized_id[3])) != 0;
}

AmbulanceStatus CircularAmbulance::registerAmbulance(const std::string& raw_id) {
    const std::string normalized_id = normalizeId(raw_id);
    if (!isValidAmbulanceId(normalized_id)) {
        return AmbulanceStatus::InvalidIdFormat;
    }
    if (size_ >= max_capacity_) {
        return AmbulanceStatus::CapacityExceeded;
    }
    if (containsId(normalized_id)) {
        return AmbulanceStatus::DuplicateId;
    }

    Node* node = new Node{normalized_id, nullptr};
    if (rear_ == nullptr) {
        node->next = node;
        rear_ = node;
    } else {
        node->next = rear_->next;
        rear_->next = node;
        rear_ = node;
    }
    ++size_;
    return AmbulanceStatus::Ok;
}

AmbulanceStatus CircularAmbulance::removeAmbulance(const std::string& raw_id) {
    const std::string normalized_id = normalizeId(raw_id);
    if (!isValidAmbulanceId(normalized_id)) {
        return AmbulanceStatus::InvalidIdFormat;
    }
    if (rear_ == nullptr) {
        return AmbulanceStatus::NotFound;
    }

    Node* prev = rear_;
    Node* cur = rear_->next;
    for (std::size_t i = 0; i < size_; ++i) {
        if (cur->id == normalized_id) {
            if (size_ == 1) {
                delete cur;
                rear_ = nullptr;
            } else {
                prev->next = cur->next;
                if (cur == rear_) {
                    rear_ = prev;
                }
                delete cur;
            }
            --size_;
            return AmbulanceStatus::Ok;
        }
        prev = cur;
        cur = cur->next;
    }
    return AmbulanceStatus::NotFound;
}

std::optional<std::string> CircularAmbulance::rotateShift() {
    if (rear_ == nullptr) {
        return std::nullopt;
    }
    // Advance front by moving rear_ to the former front node (O(1) rotation).
    rear_ = rear_->next;
    return rear_->next->id;
}

std::optional<std::string> CircularAmbulance::activeUnit() const {
    if (rear_ == nullptr) {
        return std::nullopt;
    }
    return rear_->next->id;
}

bool CircularAmbulance::containsId(const std::string& raw_id) const {
    const std::string normalized_id = normalizeId(raw_id);
    if (!isValidAmbulanceId(normalized_id) || rear_ == nullptr) {
        return false;
    }
    const Node* cur = rear_->next;
    for (std::size_t i = 0; i < size_; ++i) {
        if (cur->id == normalized_id) {
            return true;
        }
        cur = cur->next;
    }
    return false;
}

std::vector<std::string> CircularAmbulance::scheduleOrder() const {
    std::vector<std::string> order;
    order.reserve(size_);
    if (rear_ == nullptr) {
        return order;
    }
    const Node* cur = rear_->next;
    for (std::size_t i = 0; i < size_; ++i) {
        order.push_back(cur->id);
        cur = cur->next;
    }
    return order;
}

std::string CircularAmbulance::formatRotationRing() const {
    if (rear_ == nullptr) {
        return "(empty)";
    }
    const std::vector<std::string> order = scheduleOrder();
    if (order.size() == 1) {
        return order[0] + " -> " + order[0];
    }
    std::ostringstream oss;
    for (const std::string& unit_id : order) {
        oss << unit_id << " -> ";
    }
    oss << order.front();
    return oss.str();
}

void CircularAmbulance::clear() noexcept {
    if (rear_ == nullptr) {
        return;
    }
    Node* head = rear_->next;
    rear_->next = nullptr;  // Break cycle before linear deallocation
    while (head != nullptr) {
        Node* temp = head;
        head = head->next;
        delete temp;
    }
    rear_ = nullptr;
    size_ = 0;
}

}  // namespace hospital
