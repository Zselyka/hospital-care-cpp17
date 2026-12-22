#ifndef HOSPITAL_SUPPLY_HPP
#define HOSPITAL_SUPPLY_HPP

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace hospital {

struct SupplyItem {
    std::string type;
    int quantity = 0;
    std::string batch_id;
    std::string expiry_date;  // ISO-8601 format: YYYY-MM-DD
};

enum class SupplyStatus {
    Ok,
    InvalidInput,
    InvalidBatchId,
    InvalidQuantity,
    InvalidExpiryDate,
    DuplicateBatch,
    CapacityExceeded,
    IoError
};

enum class AlertSeverity {
    LowStock,
    ExpiringSoon,
    Expired
};

struct SupplyAlert {
    AlertSeverity severity;
    std::string batch_id;
    std::string type;
    std::string detail;
};

const char* toString(SupplyStatus status) noexcept;
const char* toString(AlertSeverity severity) noexcept;

// Featured module (Medical Supply Manager): LIFO singly-linked inventory stack
// with bounded capacity, duplicate-batch prevention, expiry/low-stock alerting,
// and RFC-4180 CSV persistence.
class SupplyStack {
public:
    static constexpr std::size_t kDefaultCapacity = 500;
    static constexpr int kDefaultLowStockThreshold = 15;

    explicit SupplyStack(std::size_t max_capacity = kDefaultCapacity,
                         int low_stock_threshold = kDefaultLowStockThreshold) noexcept;
    ~SupplyStack() noexcept;

    SupplyStack(const SupplyStack&) = delete;
    SupplyStack& operator=(const SupplyStack&) = delete;

    SupplyStack(SupplyStack&& other) noexcept;
    SupplyStack& operator=(SupplyStack&& other) noexcept;

    static std::string normalizeBatchId(const std::string& raw_batch);
    static bool isValidBatchId(const std::string& normalized_batch) noexcept;
    static bool isValidIsoDate(const std::string& date) noexcept;

    SupplyStatus push(const std::string& type,
                      int quantity,
                      const std::string& raw_batch_id,
                      const std::string& expiry_date = "2099-12-31");
    std::optional<SupplyItem> pop() noexcept;
    std::optional<SupplyItem> peek() const;

    bool containsBatch(const std::string& raw_batch_id) const;
    std::vector<SupplyItem> snapshot() const;

    std::vector<SupplyItem> lowStockItems() const;
    std::vector<SupplyAlert> checkAlerts(const std::string& reference_date,
                                         int expiring_within_days = 30) const;

    SupplyStatus saveToCsv(const std::string& filepath) const;
    SupplyStatus loadFromCsv(const std::string& filepath);

    std::size_t size() const noexcept { return size_; }
    std::size_t capacity() const noexcept { return max_capacity_; }
    int lowStockThreshold() const noexcept { return low_stock_threshold_; }
    void setLowStockThreshold(int threshold) noexcept;
    int totalUnits() const noexcept;
    bool empty() const noexcept { return size_ == 0; }
    bool isFull() const noexcept { return size_ >= max_capacity_; }

    void clear() noexcept;

private:
    struct Node {
        SupplyItem item;
        Node* next;
    };

    Node* top_;
    std::size_t size_;
    std::size_t max_capacity_;
    int low_stock_threshold_;
};

}  // namespace hospital

#endif  // HOSPITAL_SUPPLY_HPP
