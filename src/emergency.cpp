#include "emergency.hpp"

#include <cctype>
#include <utility>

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

std::string toLowerCopy(const std::string& input) {
    std::string out = input;
    for (char& ch : out) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return out;
}

// Returns true if lhs should be processed strictly ahead of rhs.
bool hasHigherUrgency(const EmergencyCase& lhs, const EmergencyCase& rhs) noexcept {
    if (lhs.priority != rhs.priority) {
        return lhs.priority < rhs.priority;  // 1 (Critical) outranks 5 (Minor)
    }
    return lhs.sequence_id < rhs.sequence_id;  // Deterministic FIFO tie-breaker
}

}  // namespace

const char* toString(EmergencyStatus status) noexcept {
    switch (status) {
        case EmergencyStatus::Ok:
            return "OK";
        case EmergencyStatus::InvalidInput:
            return "Patient name and emergency type must be non-empty";
        case EmergencyStatus::InvalidPriority:
            return "Priority must be between 1 (Critical) and 5 (Minor)";
        case EmergencyStatus::DuplicateCase:
            return "Duplicate pending emergency case for same patient and type";
        case EmergencyStatus::CapacityExceeded:
            return "Emergency triage queue has reached capacity";
    }
    return "Unknown emergency status";
}

PriorityEmergency::PriorityEmergency(std::size_t max_capacity) noexcept
    : head_(nullptr),
      size_(0),
      max_capacity_(max_capacity),
      next_sequence_(1) {}

PriorityEmergency::~PriorityEmergency() noexcept {
    clear();
}

PriorityEmergency::PriorityEmergency(PriorityEmergency&& other) noexcept
    : head_(other.head_),
      size_(other.size_),
      max_capacity_(other.max_capacity_),
      next_sequence_(other.next_sequence_) {
    other.head_ = nullptr;
    other.size_ = 0;
}

PriorityEmergency& PriorityEmergency::operator=(PriorityEmergency&& other) noexcept {
    if (this != &other) {
        clear();
        head_ = other.head_;
        size_ = other.size_;
        max_capacity_ = other.max_capacity_;
        next_sequence_ = other.next_sequence_;
        other.head_ = nullptr;
        other.size_ = 0;
    }
    return *this;
}

EmergencyStatus PriorityEmergency::logCase(const std::string& patient_name,
                                           const std::string& emergency_type,
                                           int priority) {
    const std::string clean_name = trimCopy(patient_name);
    const std::string clean_type = trimCopy(emergency_type);
    if (clean_name.empty() || clean_type.empty()) {
        return EmergencyStatus::InvalidInput;
    }

    if (priority < kHighestPriority || priority > kLowestPriority) {
        return EmergencyStatus::InvalidPriority;
    }

    if (size_ >= max_capacity_) {
        return EmergencyStatus::CapacityExceeded;
    }

    if (containsCase(clean_name, clean_type)) {
        return EmergencyStatus::DuplicateCase;
    }

    EmergencyCase item{
        clean_name,
        clean_type,
        priority,
        next_sequence_++,
        std::time(nullptr)
    };
    Node* node = new Node{std::move(item), nullptr};

    if (head_ == nullptr || hasHigherUrgency(node->data, head_->data)) {
        node->next = head_;
        head_ = node;
    } else {
        Node* cur = head_;
        while (cur->next != nullptr && !hasHigherUrgency(node->data, cur->next->data)) {
            cur = cur->next;
        }
        node->next = cur->next;
        cur->next = node;
    }

    ++size_;
    return EmergencyStatus::Ok;
}

std::optional<EmergencyCase> PriorityEmergency::processCritical() noexcept {
    if (head_ == nullptr) {
        return std::nullopt;
    }
    Node* old_head = head_;
    EmergencyCase top_case = std::move(old_head->data);
    head_ = old_head->next;
    delete old_head;
    --size_;
    return top_case;
}

std::optional<EmergencyCase> PriorityEmergency::peekCritical() const {
    if (head_ == nullptr) {
        return std::nullopt;
    }
    return head_->data;
}

bool PriorityEmergency::containsCase(const std::string& patient_name,
                                     const std::string& emergency_type) const {
    const std::string target_name = toLowerCopy(trimCopy(patient_name));
    const std::string target_type = toLowerCopy(trimCopy(emergency_type));
    for (const Node* cur = head_; cur != nullptr; cur = cur->next) {
        if (toLowerCopy(cur->data.patient_name) == target_name &&
            toLowerCopy(cur->data.emergency_type) == target_type) {
            return true;
        }
    }
    return false;
}

std::vector<EmergencyCase> PriorityEmergency::snapshot() const {
    std::vector<EmergencyCase> result;
    result.reserve(size_);
    for (const Node* cur = head_; cur != nullptr; cur = cur->next) {
        result.push_back(cur->data);
    }
    return result;
}

void PriorityEmergency::clear() noexcept {
    while (head_ != nullptr) {
        Node* temp = head_;
        head_ = head_->next;
        delete temp;
    }
    size_ = 0;
}

}  // namespace hospital
