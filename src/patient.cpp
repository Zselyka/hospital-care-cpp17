#include "patient.hpp"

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

}  // namespace

const char* toString(PatientStatus status) noexcept {
    switch (status) {
        case PatientStatus::Ok:
            return "OK";
        case PatientStatus::InvalidIdFormat:
            return "Invalid patient ID format (expected PXXX)";
        case PatientStatus::InvalidInput:
            return "Patient name and condition must be non-empty";
        case PatientStatus::DuplicateId:
            return "Duplicate patient ID already in queue";
        case PatientStatus::CapacityExceeded:
            return "Patient admission queue has reached capacity";
    }
    return "Unknown patient status";
}

PatientQueue::PatientQueue(std::size_t max_capacity) noexcept
    : front_(nullptr),
      rear_(nullptr),
      size_(0),
      max_capacity_(max_capacity) {}

PatientQueue::~PatientQueue() noexcept {
    clear();
}

PatientQueue::PatientQueue(PatientQueue&& other) noexcept
    : front_(other.front_),
      rear_(other.rear_),
      size_(other.size_),
      max_capacity_(other.max_capacity_) {
    other.front_ = nullptr;
    other.rear_ = nullptr;
    other.size_ = 0;
}

PatientQueue& PatientQueue::operator=(PatientQueue&& other) noexcept {
    if (this != &other) {
        clear();
        front_ = other.front_;
        rear_ = other.rear_;
        size_ = other.size_;
        max_capacity_ = other.max_capacity_;
        other.front_ = nullptr;
        other.rear_ = nullptr;
        other.size_ = 0;
    }
    return *this;
}

std::string PatientQueue::normalizeId(const std::string& raw_id) {
    std::string normalized = trimCopy(raw_id);
    for (char& ch : normalized) {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    return normalized;
}

bool PatientQueue::isValidPatientId(const std::string& normalized_id) noexcept {
    if (normalized_id.size() != 4 || normalized_id[0] != 'P') {
        return false;
    }
    return std::isdigit(static_cast<unsigned char>(normalized_id[1])) != 0 &&
           std::isdigit(static_cast<unsigned char>(normalized_id[2])) != 0 &&
           std::isdigit(static_cast<unsigned char>(normalized_id[3])) != 0;
}

PatientStatus PatientQueue::admit(const std::string& raw_id,
                                  const std::string& name,
                                  const std::string& condition) {
    const std::string normalized_id = normalizeId(raw_id);
    if (!isValidPatientId(normalized_id)) {
        return PatientStatus::InvalidIdFormat;
    }

    const std::string clean_name = trimCopy(name);
    const std::string clean_condition = trimCopy(condition);
    if (clean_name.empty() || clean_condition.empty()) {
        return PatientStatus::InvalidInput;
    }

    if (size_ >= max_capacity_) {
        return PatientStatus::CapacityExceeded;
    }

    const int numeric_id = (normalized_id[1] - '0') * 100 +
                           (normalized_id[2] - '0') * 10 +
                           (normalized_id[3] - '0');

    for (const Node* cur = front_; cur != nullptr; cur = cur->next) {
        if (cur->record.numeric_id == numeric_id) {
            return PatientStatus::DuplicateId;
        }
    }

    PatientRecord rec{numeric_id, normalized_id, clean_name, clean_condition};
    Node* node = new Node{std::move(rec), nullptr};
    if (rear_ == nullptr) {
        front_ = node;
        rear_ = node;
    } else {
        rear_->next = node;
        rear_ = node;
    }
    ++size_;
    return PatientStatus::Ok;
}

std::optional<PatientRecord> PatientQueue::discharge() noexcept {
    if (front_ == nullptr) {
        return std::nullopt;
    }
    Node* old_front = front_;
    PatientRecord discharged = std::move(old_front->record);
    front_ = old_front->next;
    if (front_ == nullptr) {
        rear_ = nullptr;
    }
    delete old_front;
    --size_;
    return discharged;
}

std::optional<PatientRecord> PatientQueue::peek() const {
    if (front_ == nullptr) {
        return std::nullopt;
    }
    return front_->record;
}

bool PatientQueue::containsId(const std::string& raw_id) const {
    const std::string normalized_id = normalizeId(raw_id);
    if (!isValidPatientId(normalized_id)) {
        return false;
    }
    for (const Node* cur = front_; cur != nullptr; cur = cur->next) {
        if (cur->record.full_id == normalized_id) {
            return true;
        }
    }
    return false;
}

std::vector<PatientRecord> PatientQueue::snapshot() const {
    std::vector<PatientRecord> result;
    result.reserve(size_);
    for (const Node* cur = front_; cur != nullptr; cur = cur->next) {
        result.push_back(cur->record);
    }
    return result;
}

void PatientQueue::clear() noexcept {
    while (front_ != nullptr) {
        Node* temp = front_;
        front_ = front_->next;
        delete temp;
    }
    rear_ = nullptr;
    size_ = 0;
}

}  // namespace hospital
