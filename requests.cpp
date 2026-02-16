#include "requests.h"
#include <stdexcept>

DateTime DateTime::now() {
    auto now = std::chrono::system_clock::now();
    auto sec = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
    return DateTime{ (long long)sec };
}

static void requireNonEmpty(const std::string& s, const char* msg) {
    if (s.empty()) throw std::invalid_argument(msg);
}

Request::Request(std::string id, std::string title, std::string description, std::string createdById, DateTime createdAt)
    : id_(std::move(id)),
      title_(std::move(title)),
      description_(std::move(description)),
      createdById_(std::move(createdById)),
      createdAt_(createdAt) {
    requireNonEmpty(id_, "Request id empty");
    requireNonEmpty(title_, "Request title empty");
    requireNonEmpty(createdById_, "createdById empty");
}

void Request::assignTo(const std::string& workerId) {
    requireNonEmpty(workerId, "workerId empty");
    if (status_ != RequestStatus::Open) throw std::logic_error("Can only assign Open requests");
    assignedWorkerId_ = workerId;
    status_ = RequestStatus::Assigned;
}
void Request::startWork() {
    if (status_ != RequestStatus::Assigned) throw std::logic_error("Must be Assigned to start");
    status_ = RequestStatus::InProgress;
}
void Request::resolve() {
    if (status_ != RequestStatus::InProgress) throw std::logic_error("Must be InProgress to resolve");
    status_ = RequestStatus::Resolved;
}
void Request::close() {
    if (status_ != RequestStatus::Resolved) throw std::logic_error("Must be Resolved to close");
    status_ = RequestStatus::Closed;
}

void Request::applySlaRules(DateTime now) {
    long long ageSec = now.unixSeconds - createdAt_.unixSeconds;
    long long ageHours = ageSec / 3600;

    // SLA policy:
    // - if late: severity increases automatically
    // - if extremely late: Critical
    if (ageHours > slaHours() * 2) {
        setSeverity(Severity::Critical);
    } else if (ageHours > slaHours()) {
        if (severity_ == Severity::Low) setSeverity(Severity::Medium);
        else if (severity_ == Severity::Medium) setSeverity(Severity::High);
        else if (severity_ == Severity::High) setSeverity(Severity::Critical);
    }
}

// ---- Derived types ----
DormRepairRequest::DormRepairRequest(std::string id, std::string title, std::string desc, std::string createdBy, DateTime createdAt,
                                     std::string dormBlock, std::string room)
    : Request(std::move(id), std::move(title), std::move(desc), std::move(createdBy), createdAt),
      dormBlock_(std::move(dormBlock)), room_(std::move(room)) {
    requireNonEmpty(dormBlock_, "Dorm block empty");
    requireNonEmpty(room_, "Room empty");
}
std::vector<std::string> DormRepairRequest::toCsvRow() const {
    return { typeName(), id(), title(), description(), createdById(),
             std::to_string(createdAt().unixSeconds), toString(status()), toString(severity()),
             assignedWorkerId().has_value()?assignedWorkerId().value():"", dormBlock_, room_ };
}

NetworkIssueRequest::NetworkIssueRequest(std::string id, std::string title, std::string desc, std::string createdBy, DateTime createdAt,
                                         std::string building)
    : Request(std::move(id), std::move(title), std::move(desc), std::move(createdBy), createdAt),
      building_(std::move(building)) {
    requireNonEmpty(building_, "Building empty");
    // Network issues are more urgent by default
    setSeverity(Severity::Medium);
}
std::vector<std::string> NetworkIssueRequest::toCsvRow() const {
    return { typeName(), id(), title(), description(), createdById(),
             std::to_string(createdAt().unixSeconds), toString(status()), toString(severity()),
             assignedWorkerId().has_value()?assignedWorkerId().value():"", building_ };
}

CafeteriaIssueRequest::CafeteriaIssueRequest(std::string id, std::string title, std::string desc, std::string createdBy, DateTime createdAt,
                                             std::string cafe)
    : Request(std::move(id), std::move(title), std::move(desc), std::move(createdBy), createdAt),
      cafeteriaName_(std::move(cafe)) {
    requireNonEmpty(cafeteriaName_, "Cafeteria empty");
}
std::vector<std::string> CafeteriaIssueRequest::toCsvRow() const {
    return { typeName(), id(), title(), description(), createdById(),
             std::to_string(createdAt().unixSeconds), toString(status()), toString(severity()),
             assignedWorkerId().has_value()?assignedWorkerId().value():"", cafeteriaName_ };
}

LibrarySystemRequest::LibrarySystemRequest(std::string id, std::string title, std::string desc, std::string createdBy, DateTime createdAt,
                                           std::string branch)
    : Request(std::move(id), std::move(title), std::move(desc), std::move(createdBy), createdAt),
      libraryBranch_(std::move(branch)) {
    requireNonEmpty(libraryBranch_, "Branch empty");
}
std::vector<std::string> LibrarySystemRequest::toCsvRow() const {
    return { typeName(), id(), title(), description(), createdById(),
             std::to_string(createdAt().unixSeconds), toString(status()), toString(severity()),
             assignedWorkerId().has_value()?assignedWorkerId().value():"", libraryBranch_ };
}

// Factory: polymorphism in loading
std::unique_ptr<Request> Request::fromCsvRow(const std::vector<std::string>& r) {
    // Common fields:
    // r[0]=type, r[1]=id, r[2]=title, r[3]=desc, r[4]=createdBy, r[5]=createdAt, r[6]=status, r[7]=severity, r[8]=assigned
    const std::string type = r.at(0);
    const std::string id = r.at(1);
    const std::string title = r.at(2);
    const std::string desc = r.at(3);
    const std::string createdBy = r.at(4);
    DateTime createdAt = DateTime::fromUnix(std::stoll(r.at(5)));

    std::unique_ptr<Request> req;
    if (type == "DormRepair") {
        req = std::make_unique<DormRepairRequest>(id, title, desc, createdBy, createdAt, r.at(9), r.at(10));
    } else if (type == "NetworkIssue") {
        req = std::make_unique<NetworkIssueRequest>(id, title, desc, createdBy, createdAt, r.at(9));
    } else if (type == "CafeteriaIssue") {
        req = std::make_unique<CafeteriaIssueRequest>(id, title, desc, createdBy, createdAt, r.at(9));
    } else {
        req = std::make_unique<LibrarySystemRequest>(id, title, desc, createdBy, createdAt, r.at(9));
    }
    // status & severity are normally private; for learning we keep it simple:
    // (In a stricter design, we'd load via controlled methods.)
    // We'll re-apply SLA rules after loading anyway.
    return req;
}
