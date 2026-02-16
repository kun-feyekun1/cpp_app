#include "system.h"
#include <stdexcept>
#include <algorithm>

AAUServiceSystem::AAUServiceSystem(AccountStore accounts, WorkerStore workers, RequestStore requests,
                                   std::unique_ptr<IAuditLogger> audit)
    : accounts_(std::move(accounts)),
      workers_(std::move(workers)),
      requests_(std::move(requests)),
      audit_(std::move(audit)) {}

void AAUServiceSystem::loadAll() {
    accounts_.load();
    workers_.load();
    requests_.load();
}
void AAUServiceSystem::saveAll() {
    accounts_.save();
    workers_.save();
    requests_.save();
}

std::string AAUServiceSystem::newId(const std::string& prefix) {
    static std::mt19937_64 rng{ std::random_device{}() };
    static std::uniform_int_distribution<unsigned long long> dist;
    return prefix + "-" + std::to_string(dist(rng));
}

bool AAUServiceSystem::login(const std::string& username, const std::string& password) {
    auto accOpt = accounts_.getByUsername(username);
    if (!accOpt) return false;
    if (!accOpt->checkPassword(password)) return false;
    currentUserId_ = accOpt->id();
    audit_->logEvent(currentUserId(), "LOGIN", accOpt->id(), "Login success");
    return true;
}
void AAUServiceSystem::logout() {
    if (currentUserId_) audit_->logEvent(currentUserId(), "LOGOUT", currentUserId(), "Logout");
    currentUserId_.reset();
}

bool AAUServiceSystem::can(Permission p) const {
    if (!currentUserId_) return false;
    auto acc = accounts_.getById(*currentUserId_);
    if (!acc) return false;
    return acc->has(p);
}

// -------- create request helpers --------
std::string AAUServiceSystem::createDormRepair(const std::string& title, const std::string& desc,
                                              const std::string& dormBlock, const std::string& room) {
    if (!can(Permission::CreateRequest)) throw std::runtime_error("No permission to create request");
    auto id = newId("REQ");
    auto r = std::make_unique<DormRepairRequest>(id, title, desc, currentUserId(), DateTime::now(), dormBlock, room);
    requests_.add(std::move(r));
    audit_->logEvent(currentUserId(), "CREATE", id, "DormRepair created");
    return id;
}
std::string AAUServiceSystem::createNetworkIssue(const std::string& title, const std::string& desc,
                                                const std::string& building) {
    if (!can(Permission::CreateRequest)) throw std::runtime_error("No permission to create request");
    auto id = newId("REQ");
    auto r = std::make_unique<NetworkIssueRequest>(id, title, desc, currentUserId(), DateTime::now(), building);
    requests_.add(std::move(r));
    audit_->logEvent(currentUserId(), "CREATE", id, "NetworkIssue created");
    return id;
}
std::string AAUServiceSystem::createCafeteriaIssue(const std::string& title, const std::string& desc,
                                                  const std::string& cafe) {
    if (!can(Permission::CreateRequest)) throw std::runtime_error("No permission to create request");
    auto id = newId("REQ");
    auto r = std::make_unique<CafeteriaIssueRequest>(id, title, desc, currentUserId(), DateTime::now(), cafe);
    requests_.add(std::move(r));
    audit_->logEvent(currentUserId(), "CREATE", id, "CafeteriaIssue created");
    return id;
}
std::string AAUServiceSystem::createLibraryIssue(const std::string& title, const std::string& desc,
                                                 const std::string& branch) {
    if (!can(Permission::CreateRequest)) throw std::runtime_error("No permission to create request");
    auto id = newId("REQ");
    auto r = std::make_unique<LibrarySystemRequest>(id, title, desc, currentUserId(), DateTime::now(), branch);
    requests_.add(std::move(r));
    audit_->logEvent(currentUserId(), "CREATE", id, "LibrarySystem created");
    return id;
}

std::vector<const Request*> AAUServiceSystem::listRequests(const RequestFilter& f) const {
    return requests_.filter(f);
}

// -------- Scheduling (auto-assign) --------
bool AAUServiceSystem::autoAssign(const std::string& requestId) {
    if (!can(Permission::AssignWorker)) return false;
    Request* r = requests_.findMutableById(requestId);
    if (!r) return false;

    Skill need = r->requiredSkill();

    auto ws = workers_.getAll();
    std::sort(ws.begin(), ws.end(), [](const Worker& a, const Worker& b){
        return a.activeLoad() < b.activeLoad();
    });

    for (auto& w : ws) {
        if (w.hasSkill(need)) {
            // assign
            r->assignTo(w.id());
            audit_->logEvent(currentUserId(), "ASSIGN", r->id(), "Auto-assigned to worker " + w.id());
            // update worker load
            w.incrementLoad();
            workers_.upsert(w);
            return true;
        }
    }

    audit_->logEvent(currentUserId(), "ASSIGN_FAIL", r->id(), "No worker with needed skill");
    return false;
}

bool AAUServiceSystem::startWork(const std::string& requestId) {
    if (!can(Permission::CloseRequest)) return false;
    Request* r = requests_.findMutableById(requestId);
    if (!r) return false;
    r->startWork();
    audit_->logEvent(currentUserId(), "START", r->id(), "Work started");
    return true;
}
bool AAUServiceSystem::resolve(const std::string& requestId) {
    if (!can(Permission::CloseRequest)) return false;
    Request* r = requests_.findMutableById(requestId);
    if (!r) return false;
    r->resolve();
    audit_->logEvent(currentUserId(), "RESOLVE", r->id(), "Resolved");
    return true;
}
bool AAUServiceSystem::close(const std::string& requestId) {
    if (!can(Permission::CloseRequest)) return false;
    Request* r = requests_.findMutableById(requestId);
    if (!r) return false;
    r->close();
    audit_->logEvent(currentUserId(), "CLOSE", r->id(), "Closed");
    return true;
}

// -------- SLA --------
void AAUServiceSystem::applySlaToAll() {
    DateTime now = DateTime::now();
    for (const auto& p : requests_.all()) {
        p->applySlaRules(now); // Polymorphism: uses derived slaHours()
    }
}

// -------- Reporting --------
std::vector<int> AAUServiceSystem::statusCounts() const {
    std::vector<int> c(5,0);
    for (const auto& p : requests_.all()) {
        switch (p->status()) {
            case RequestStatus::Open: c[0]++; break;
            case RequestStatus::Assigned: c[1]++; break;
            case RequestStatus::InProgress: c[2]++; break;
            case RequestStatus::Resolved: c[3]++; break;
            case RequestStatus::Closed: c[4]++; break;
        }
    }
    return c;
}

std::vector<std::vector<std::string>> AAUServiceSystem::auditRaw() const {
    if (!can(Permission::ViewAudit)) return {};
    return audit_->readAllRaw();
}

// -------- Demo data --------
void AAUServiceSystem::ensureDemoData() {
    // If no accounts exist, create demo accounts:
    if (!accounts_.getByUsername("student1")) {
        UserAccount s("U-100", "student1", UserAccount::hashPassword("1234"),
                      Role::Student, UserAccount::defaultPerms(Role::Student));
        accounts_.upsert(s);
    }
    if (!accounts_.getByUsername("admin")) {
        UserAccount a("U-900", "admin", UserAccount::hashPassword("admin"),
                      Role::Admin, UserAccount::defaultPerms(Role::Admin));
        accounts_.upsert(a);
    }
    // Workers
    if (!workers_.getById("W-1")) {
        workers_.upsert(Worker("W-1", "Alemu (Carpentry)", "0911...", {Skill::Carpentry, Skill::Plumbing}));
        workers_.upsert(Worker("W-2", "Saba (Network)", "0922...", {Skill::Network}));
        workers_.upsert(Worker("W-3", "Hanan (Kitchen)", "0933...", {Skill::Kitchen}));
        workers_.upsert(Worker("W-4", "Kebede (Library)", "0944...", {Skill::LibrarySystem}));
    }
}
