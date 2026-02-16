#pragma once
#include "interfaces.h"
#include <string>
#include <memory>

// ===================
// Abstraction + Polymorphism
// - Request is abstract base class
// - Derived types override behaviors
// ===================

class Request : public IHasId, public ICsvSerializable {
private:
    std::string id_;
    std::string title_;
    std::string description_;
    std::string createdById_;
    DateTime createdAt_;
    RequestStatus status_ = RequestStatus::Open;
    Severity severity_ = Severity::Low;
    std::optional<std::string> assignedWorkerId_;

protected:
    // Encapsulation: derived classes can adjust severity through controlled method
    void setSeverity(Severity s) { severity_ = s; }

public:
    Request(std::string id, std::string title, std::string description, std::string createdById, DateTime createdAt);
    virtual ~Request() = default;

    // Encapsulation: read-only getters
    std::string id() const override { return id_; }
    const std::string& title() const { return title_; }
    const std::string& description() const { return description_; }
    const std::string& createdById() const { return createdById_; }
    DateTime createdAt() const { return createdAt_; }
    RequestStatus status() const { return status_; }
    Severity severity() const { return severity_; }
    const std::optional<std::string>& assignedWorkerId() const { return assignedWorkerId_; }

    // Abstraction: each request type defines its own SLA hours and skill needs
    virtual std::string typeName() const = 0;
    virtual int slaHours() const = 0;
    virtual Skill requiredSkill() const = 0;

    // Encapsulation: safe state transitions
    void assignTo(const std::string& workerId);
    void startWork();
    void resolve();
    void close();

    // SLA escalation
    void applySlaRules(DateTime now);

    // Factory load/save
    static std::unique_ptr<Request> fromCsvRow(const std::vector<std::string>& r);
};

// -------- Concrete Request Types (Inheritance) --------
class DormRepairRequest : public Request {
private:
    std::string dormBlock_;
    std::string room_;

public:
    DormRepairRequest(std::string id, std::string title, std::string desc, std::string createdBy, DateTime createdAt,
                      std::string dormBlock, std::string room);

    std::string typeName() const override { return "DormRepair"; }
    int slaHours() const override { return 48; }            // 2 days typical
    Skill requiredSkill() const override { return Skill::Carpentry; }

    std::vector<std::string> toCsvRow() const override;
};

class NetworkIssueRequest : public Request {
private:
    std::string building_;
public:
    NetworkIssueRequest(std::string id, std::string title, std::string desc, std::string createdBy, DateTime createdAt,
                        std::string building);

    std::string typeName() const override { return "NetworkIssue"; }
    int slaHours() const override { return 12; }            // urgent
    Skill requiredSkill() const override { return Skill::Network; }

    std::vector<std::string> toCsvRow() const override;
};

class CafeteriaIssueRequest : public Request {
private:
    std::string cafeteriaName_;
public:
    CafeteriaIssueRequest(std::string id, std::string title, std::string desc, std::string createdBy, DateTime createdAt,
                          std::string cafe);

    std::string typeName() const override { return "CafeteriaIssue"; }
    int slaHours() const override { return 24; }
    Skill requiredSkill() const override { return Skill::Kitchen; }

    std::vector<std::string> toCsvRow() const override;
};

class LibrarySystemRequest : public Request {
private:
    std::string libraryBranch_;
public:
    LibrarySystemRequest(std::string id, std::string title, std::string desc, std::string createdBy, DateTime createdAt,
                         std::string branch);

    std::string typeName() const override { return "LibrarySystem"; }
    int slaHours() const override { return 36; }
    Skill requiredSkill() const override { return Skill::LibrarySystem; }

    std::vector<std::string> toCsvRow() const override;
};
