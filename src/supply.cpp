#include "supply.hpp"

#include <cctype>
#include <cstdint>
#include <fstream>
#include <sstream>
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

bool parseDateParts(const std::string& date, int& year, int& month, int& day) noexcept {
    if (date.size() != 10 || date[4] != '-' || date[7] != '-') {
        return false;
    }
    const std::size_t digit_indices[8] = {0, 1, 2, 3, 5, 6, 8, 9};
    for (std::size_t idx : digit_indices) {
        if (std::isdigit(static_cast<unsigned char>(date[idx])) == 0) {
            return false;
        }
    }

    year = (date[0] - '0') * 1000 + (date[1] - '0') * 100 +
           (date[2] - '0') * 10 + (date[3] - '0');
    month = (date[5] - '0') * 10 + (date[6] - '0');
    day = (date[8] - '0') * 10 + (date[9] - '0');

    if (year < 1900 || year > 2999 || month < 1 || month > 12) {
        return false;
    }

    const bool leap = (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
    static constexpr int kDaysInMonth[12] = {
        31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
    };
    const int max_day = (month == 2 && leap) ? 29 : kDaysInMonth[month - 1];
    return day >= 1 && day <= max_day;
}

// Howard Hinnant's civil-to-days Gregorian conversion (timezone-independent).
std::int64_t daysFromCivil(int y, int m, int d) noexcept {
    y -= (m <= 2) ? 1 : 0;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned mp = static_cast<unsigned>(m > 2 ? m - 3 : m + 9);
    const unsigned doy = (153U * mp + 2U) / 5U + static_cast<unsigned>(d) - 1U;
    const unsigned doe = yoe * 365U + yoe / 4U - yoe / 100U + doy;
    return static_cast<std::int64_t>(era) * 146097 +
           static_cast<std::int64_t>(doe) - 719468;
}

std::string csvEscape(const std::string& field) {
    bool needs_quotes = false;
    for (char ch : field) {
        if (ch == ',' || ch == '"' || ch == '\n' || ch == '\r') {
            needs_quotes = true;
            break;
        }
    }
    if (!needs_quotes) {
        return field;
    }
    std::string escaped;
    escaped.reserve(field.size() + 2);
    escaped.push_back('"');
    for (char ch : field) {
        if (ch == '"') {
            escaped.push_back('"');
        }
        escaped.push_back(ch);
    }
    escaped.push_back('"');
    return escaped;
}

bool parseCsvRow(const std::string& line, std::vector<std::string>& fields) {
    fields.clear();
    std::string current;
    bool in_quotes = false;

    for (std::size_t i = 0; i < line.size(); ++i) {
        const char ch = line[i];
        if (in_quotes) {
            if (ch == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    current.push_back('"');
                    ++i;
                } else {
                    in_quotes = false;
                }
            } else {
                current.push_back(ch);
            }
        } else {
            if (ch == ',') {
                fields.push_back(current);
                current.clear();
            } else if (ch == '"' && current.empty()) {
                in_quotes = true;
            } else if (ch == '\r') {
                continue;
            } else {
                current.push_back(ch);
            }
        }
    }
    if (in_quotes) {
        return false;
    }
    fields.push_back(current);
    return true;
}

}  // namespace

const char* toString(SupplyStatus status) noexcept {
    switch (status) {
        case SupplyStatus::Ok:
            return "OK";
        case SupplyStatus::InvalidInput:
            return "Supply type must be non-empty";
        case SupplyStatus::InvalidBatchId:
            return "Invalid batch ID format (expected BXXX)";
        case SupplyStatus::InvalidQuantity:
            return "Supply quantity must be greater than zero";
        case SupplyStatus::InvalidExpiryDate:
            return "Invalid expiry date (expected YYYY-MM-DD)";
        case SupplyStatus::DuplicateBatch:
            return "Duplicate batch ID already exists in stack";
        case SupplyStatus::CapacityExceeded:
            return "Medical supply stack has reached capacity";
        case SupplyStatus::IoError:
            return "Failed to read or write CSV inventory file";
    }
    return "Unknown supply status";
}

const char* toString(AlertSeverity severity) noexcept {
    switch (severity) {
        case AlertSeverity::LowStock:
            return "LOW_STOCK";
        case AlertSeverity::ExpiringSoon:
            return "EXPIRING_SOON";
        case AlertSeverity::Expired:
            return "EXPIRED";
    }
    return "UNKNOWN";
}

SupplyStack::SupplyStack(std::size_t max_capacity, int low_stock_threshold) noexcept
    : top_(nullptr),
      size_(0),
      max_capacity_(max_capacity),
      low_stock_threshold_(low_stock_threshold < 1 ? 1 : low_stock_threshold) {}

SupplyStack::~SupplyStack() noexcept {
    clear();
}

SupplyStack::SupplyStack(SupplyStack&& other) noexcept
    : top_(other.top_),
      size_(other.size_),
      max_capacity_(other.max_capacity_),
      low_stock_threshold_(other.low_stock_threshold_) {
    other.top_ = nullptr;
    other.size_ = 0;
}

SupplyStack& SupplyStack::operator=(SupplyStack&& other) noexcept {
    if (this != &other) {
        clear();
        top_ = other.top_;
        size_ = other.size_;
        max_capacity_ = other.max_capacity_;
        low_stock_threshold_ = other.low_stock_threshold_;
        other.top_ = nullptr;
        other.size_ = 0;
    }
    return *this;
}

std::string SupplyStack::normalizeBatchId(const std::string& raw_batch) {
    std::string normalized = trimCopy(raw_batch);
    for (char& ch : normalized) {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    return normalized;
}

bool SupplyStack::isValidBatchId(const std::string& normalized_batch) noexcept {
    if (normalized_batch.size() != 4 || normalized_batch[0] != 'B') {
        return false;
    }
    return std::isdigit(static_cast<unsigned char>(normalized_batch[1])) != 0 &&
           std::isdigit(static_cast<unsigned char>(normalized_batch[2])) != 0 &&
           std::isdigit(static_cast<unsigned char>(normalized_batch[3])) != 0;
}

bool SupplyStack::isValidIsoDate(const std::string& date) noexcept {
    int year = 0;
    int month = 0;
    int day = 0;
    return parseDateParts(date, year, month, day);
}

SupplyStatus SupplyStack::push(const std::string& type,
                               int quantity,
                               const std::string& raw_batch_id,
                               const std::string& expiry_date) {
    const std::string clean_type = trimCopy(type);
    if (clean_type.empty()) {
        return SupplyStatus::InvalidInput;
    }
    if (quantity <= 0) {
        return SupplyStatus::InvalidQuantity;
    }

    const std::string normalized_batch = normalizeBatchId(raw_batch_id);
    if (!isValidBatchId(normalized_batch)) {
        return SupplyStatus::InvalidBatchId;
    }

    const std::string clean_expiry = trimCopy(expiry_date);
    if (!isValidIsoDate(clean_expiry)) {
        return SupplyStatus::InvalidExpiryDate;
    }

    if (size_ >= max_capacity_) {
        return SupplyStatus::CapacityExceeded;
    }

    for (const Node* cur = top_; cur != nullptr; cur = cur->next) {
        if (cur->item.batch_id == normalized_batch) {
            return SupplyStatus::DuplicateBatch;
        }
    }

    SupplyItem item{clean_type, quantity, normalized_batch, clean_expiry};
    top_ = new Node{std::move(item), top_};
    ++size_;
    return SupplyStatus::Ok;
}

std::optional<SupplyItem> SupplyStack::pop() noexcept {
    if (top_ == nullptr) {
        return std::nullopt;
    }
    Node* old_top = top_;
    SupplyItem consumed = std::move(old_top->item);
    top_ = old_top->next;
    delete old_top;
    --size_;
    return consumed;
}

std::optional<SupplyItem> SupplyStack::peek() const {
    if (top_ == nullptr) {
        return std::nullopt;
    }
    return top_->item;
}

bool SupplyStack::containsBatch(const std::string& raw_batch_id) const {
    const std::string normalized_batch = normalizeBatchId(raw_batch_id);
    if (!isValidBatchId(normalized_batch)) {
        return false;
    }
    for (const Node* cur = top_; cur != nullptr; cur = cur->next) {
        if (cur->item.batch_id == normalized_batch) {
            return true;
        }
    }
    return false;
}

std::vector<SupplyItem> SupplyStack::snapshot() const {
    std::vector<SupplyItem> items;
    items.reserve(size_);
    for (const Node* cur = top_; cur != nullptr; cur = cur->next) {
        items.push_back(cur->item);
    }
    return items;
}

std::vector<SupplyItem> SupplyStack::lowStockItems() const {
    std::vector<SupplyItem> low_items;
    for (const Node* cur = top_; cur != nullptr; cur = cur->next) {
        if (cur->item.quantity <= low_stock_threshold_) {
            low_items.push_back(cur->item);
        }
    }
    return low_items;
}

std::vector<SupplyAlert> SupplyStack::checkAlerts(const std::string& reference_date,
                                                  int expiring_within_days) const {
    std::vector<SupplyAlert> alerts;

    int ref_y = 0;
    int ref_m = 0;
    int ref_d = 0;
    const bool has_valid_ref = parseDateParts(reference_date, ref_y, ref_m, ref_d);
    const std::int64_t ref_days = has_valid_ref ? daysFromCivil(ref_y, ref_m, ref_d) : 0;
    const int window = expiring_within_days < 0 ? 0 : expiring_within_days;

    for (const Node* cur = top_; cur != nullptr; cur = cur->next) {
        const SupplyItem& item = cur->item;

        if (item.quantity <= low_stock_threshold_) {
            std::ostringstream detail;
            detail << "Quantity " << item.quantity
                   << " <= threshold " << low_stock_threshold_;
            alerts.push_back(SupplyAlert{
                AlertSeverity::LowStock,
                item.batch_id,
                item.type,
                detail.str()
            });
        }

        if (has_valid_ref) {
            int exp_y = 0;
            int exp_m = 0;
            int exp_d = 0;
            if (parseDateParts(item.expiry_date, exp_y, exp_m, exp_d)) {
                const std::int64_t delta = daysFromCivil(exp_y, exp_m, exp_d) - ref_days;
                if (delta < 0) {
                    std::ostringstream detail;
                    detail << "Expired on " << item.expiry_date
                           << " (" << (-delta) << " day(s) overdue)";
                    alerts.push_back(SupplyAlert{
                        AlertSeverity::Expired,
                        item.batch_id,
                        item.type,
                        detail.str()
                    });
                } else if (delta <= static_cast<std::int64_t>(window)) {
                    std::ostringstream detail;
                    detail << "Expires on " << item.expiry_date
                           << " (" << delta << " day(s) remaining)";
                    alerts.push_back(SupplyAlert{
                        AlertSeverity::ExpiringSoon,
                        item.batch_id,
                        item.type,
                        detail.str()
                    });
                }
            }
        }
    }

    return alerts;
}

SupplyStatus SupplyStack::saveToCsv(const std::string& filepath) const {
    std::ofstream out(filepath);
    if (!out.is_open()) {
        return SupplyStatus::IoError;
    }

    out << "batch_id,type,quantity,expiry_date\n";
    for (const Node* cur = top_; cur != nullptr; cur = cur->next) {
        out << csvEscape(cur->item.batch_id) << ','
            << csvEscape(cur->item.type) << ','
            << cur->item.quantity << ','
            << csvEscape(cur->item.expiry_date) << '\n';
    }

    return out.good() ? SupplyStatus::Ok : SupplyStatus::IoError;
}

SupplyStatus SupplyStack::loadFromCsv(const std::string& filepath) {
    std::ifstream in(filepath);
    if (!in.is_open()) {
        return SupplyStatus::IoError;
    }

    std::string header;
    if (!std::getline(in, header)) {
        return SupplyStatus::IoError;
    }
    if (!header.empty() && header.back() == '\r') {
        header.pop_back();
    }
    if (header != "batch_id,type,quantity,expiry_date") {
        return SupplyStatus::InvalidInput;
    }

    std::vector<SupplyItem> rows;
    std::string line;
    std::vector<std::string> fields;
    while (std::getline(in, line)) {
        if (trimCopy(line).empty()) {
            continue;
        }
        if (!parseCsvRow(line, fields) || fields.size() != 4) {
            return SupplyStatus::InvalidInput;
        }
        int qty = 0;
        try {
            std::size_t pos = 0;
            const std::string qty_str = trimCopy(fields[2]);
            qty = std::stoi(qty_str, &pos);
            if (pos != qty_str.size()) {
                return SupplyStatus::InvalidQuantity;
            }
        } catch (...) {
            return SupplyStatus::InvalidQuantity;
        }
        rows.push_back(SupplyItem{fields[1], qty, fields[0], fields[3]});
    }

    // Reconstruct atomically from bottom to top so the top of stack matches row 0.
    SupplyStack rebuilt(max_capacity_, low_stock_threshold_);
    for (std::size_t i = rows.size(); i > 0; --i) {
        const SupplyItem& row = rows[i - 1];
        const SupplyStatus st = rebuilt.push(row.type, row.quantity, row.batch_id, row.expiry_date);
        if (st != SupplyStatus::Ok) {
            return st;
        }
    }

    *this = std::move(rebuilt);
    return SupplyStatus::Ok;
}

void SupplyStack::setLowStockThreshold(int threshold) noexcept {
    low_stock_threshold_ = threshold < 1 ? 1 : threshold;
}

int SupplyStack::totalUnits() const noexcept {
    int total = 0;
    for (const Node* cur = top_; cur != nullptr; cur = cur->next) {
        total += cur->item.quantity;
    }
    return total;
}

void SupplyStack::clear() noexcept {
    while (top_ != nullptr) {
        Node* temp = top_;
        top_ = top_->next;
        delete temp;
    }
    size_ = 0;
}

}  // namespace hospital
