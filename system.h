#pragma once
#include "interfaces.h"
#include "stores.h"
#include <random>

// This is the "brain" of the system.
// It demonstrates OOP design:
// - Encapsulation: private state + safe methods
// - Abstraction: depends on interfaces (stores, logger)
// - Polymorphism: works with Request base pointers
class AAUServiceSystem : public IAuthProvider {
private:
    AccountStore accounts_;
    WorkerStore workers_;
    RequestStore requests_;
    std::unique_ptr<IAuditLogger> audit_;

    std::optional<std::string> currentUserId_;

    // internal helpers
    std::string newId(const std::string& prefix);

public:
    AAUServiceSystem(AccountStore accounts, WorkerStore workers, RequestStore requests,
                     std::unique_ptr<IAuditLogger> audit);

    // Persistence
    void loadAll();
    void saveAll();

    // Authentication
    bool login(const std::string& username, const std::string& password) override;
    void logout() override;
    bool isLoggedIn() const override { return currentUserId_.has_value(); }
    std::string currentUserId() const override { return currentUserId_.value_or(""); }

    // Access checks
    bool can(Permission p) const;

    // Request operations
    std::string createDormRepair(const std::string& title, const std::string& desc,
                                const std::string& dormBlock, const std::string& room);
    std::string createNetworkIssue(const std::string& title, const std::string& desc,
                                  const std::string& building);
    std::string createCafeteriaIssue(const std::string& title, const std::string& desc,
                                    const std::string& cafe);
    std::string createLibraryIssue(const std::string& title, const std::string& desc,
                                  const std::string& branch);

    std::vector<const Request*> listRequests(const RequestFilter& f) const;

    // Worker scheduling: auto-assign based on required skill + lowest load
    bool autoAssign(const std::string& requestId);

    // Status flow
    bool startWork(const std::string& requestId);
    bool resolve(const std::string& requestId);
    bool close(const std::string& requestId);

    // SLA
    void applySlaToAll();

    // Reporting (weekly stats)
    // returns: {Open, Assigned, InProgress, Resolved, Closed}
    std::vector<int> statusCounts() const;

    // For GUI
    std::vector<Worker> allWorkers() const { return workers_.getAll(); }
    std::vector<std::vector<std::string>> auditRaw() const;

    // Seed demo data (AAU-like)
    void ensureDemoData();
};
