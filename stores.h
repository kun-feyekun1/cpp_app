#pragma once
#include "interfaces.h"
#include "people.h"
#include "requests.h"
#include <string>
#include <fstream>
#include <unordered_map>

// -------------------
// CSV utilities (proper escaping)
// -------------------
std::string csvEscape(const std::string& s);
std::vector<std::string> csvSplitRow(const std::string& line);
std::string csvJoinRow(const std::vector<std::string>& cols);

// -------------------
// Concrete repositories (Persistence)
// -------------------
class AccountStore : public IRepository<UserAccount> {
private:
    std::string path_;
    std::unordered_map<std::string, UserAccount> byId_;
public:
    explicit AccountStore(std::string path);
    void load();
    void save() const;

    void upsert(const UserAccount& item) override;
    std::optional<UserAccount> getById(const std::string& id) const override;
    std::optional<UserAccount> getByUsername(const std::string& username) const;
    std::vector<UserAccount> getAll() const override;
    void remove(const std::string& id) override;
};

class WorkerStore : public IRepository<Worker> {
private:
    std::string path_;
    std::unordered_map<std::string, Worker> byId_;
public:
    explicit WorkerStore(std::string path);
    void load();
    void save() const;

    void upsert(const Worker& item) override;
    std::optional<Worker> getById(const std::string& id) const override;
    std::vector<Worker> getAll() const override;
    void remove(const std::string& id) override;
};

class RequestStore {
private:
    std::string path_;
    // store polymorphic requests
    std::vector<std::unique_ptr<Request>> items_;

public:
    explicit RequestStore(std::string path);
    void load();
    void save() const;

    const std::vector<std::unique_ptr<Request>>& all() const { return items_; }
    std::vector<const Request*> filter(const RequestFilter& f) const;

    Request* findMutableById(const std::string& id);
    void add(std::unique_ptr<Request> r);
    void remove(const std::string& id);
};

// -------------------
// Audit log store
// -------------------
class CsvAuditLogger : public IAuditLogger {
private:
    std::string path_;
public:
    explicit CsvAuditLogger(std::string path);

    void logEvent(const std::string& actorId,
                  const std::string& action,
                  const std::string& targetId,
                  const std::string& details) override;

    std::vector<std::vector<std::string>> readAllRaw() const override;
};
