#pragma once
#include <string>
#include <vector>
#include <optional>
#include <memory>
#include <chrono>

// ---------- Common types ----------
enum class Role { Student, Staff, Admin, Worker };
enum class Permission { CreateRequest, ViewAllRequests, AssignWorker, CloseRequest, ViewAudit, ViewReports };
enum class RequestStatus { Open, Assigned, InProgress, Resolved, Closed };
enum class Severity { Low, Medium, High, Critical };

inline std::string toString(RequestStatus s) {
    switch (s) {
        case RequestStatus::Open: return "Open";
        case RequestStatus::Assigned: return "Assigned";
        case RequestStatus::InProgress: return "InProgress";
        case RequestStatus::Resolved: return "Resolved";
        case RequestStatus::Closed: return "Closed";
    }
    return "Open";
}
inline std::string toString(Severity v) {
    switch (v) {
        case Severity::Low: return "Low";
        case Severity::Medium: return "Medium";
        case Severity::High: return "High";
        case Severity::Critical: return "Critical";
    }
    return "Low";
}
inline std::string toString(Role r) {
    switch (r) {
        case Role::Student: return "Student";
        case Role::Staff: return "Staff";
        case Role::Admin: return "Admin";
        case Role::Worker: return "Worker";
    }
    return "Student";
}

struct DateTime {
    // store as unix seconds for simplicity in CSV
    long long unixSeconds = 0;

    static DateTime now();
    static DateTime fromUnix(long long u) { return DateTime{u}; }
};

// ---------- Abstraction: interfaces ----------
struct IHasId {
    virtual ~IHasId() = default;
    virtual std::string id() const = 0;
};

struct ICsvSerializable {
    virtual ~ICsvSerializable() = default;
    virtual std::vector<std::string> toCsvRow() const = 0;
};

template <typename T>
struct IRepository {
    virtual ~IRepository() = default;
    virtual void upsert(const T& item) = 0;
    virtual std::optional<T> getById(const std::string& id) const = 0;
    virtual std::vector<T> getAll() const = 0;
    virtual void remove(const std::string& id) = 0;
};

struct IAuditLogger {
    virtual ~IAuditLogger() = default;
    virtual void logEvent(const std::string& actorId,
                          const std::string& action,
                          const std::string& targetId,
                          const std::string& details) = 0;
    virtual std::vector<std::vector<std::string>> readAllRaw() const = 0;
};

// Authentication abstraction
struct IAuthProvider {
    virtual ~IAuthProvider() = default;
    virtual bool login(const std::string& username, const std::string& password) = 0;
    virtual void logout() = 0;
    virtual bool isLoggedIn() const = 0;
    virtual std::string currentUserId() const = 0;
};

// ---------- Filters for search ----------
struct RequestFilter {
    std::optional<RequestStatus> status;
    std::optional<std::string> type;          // e.g., "DormRepair"
    std::optional<std::string> createdById;
    std::optional<long long> fromUnix;
    std::optional<long long> toUnix;
    std::string containsText;                // substring search
};

// ---------- Skills ----------
enum class Skill { Plumbing, Electrical, Network, Carpentry, Kitchen, LibrarySystem };

inline std::string toString(Skill s) {
    switch (s) {
        case Skill::Plumbing: return "Plumbing";
        case Skill::Electrical: return "Electrical";
        case Skill::Network: return "Network";
        case Skill::Carpentry: return "Carpentry";
        case Skill::Kitchen: return "Kitchen";
        case Skill::LibrarySystem: return "LibrarySystem";
    }
    return "Plumbing";
}
