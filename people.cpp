#include "people.h"
#include <stdexcept>
#include <sstream>
#include <functional>

static void requireNonEmpty(const std::string& s, const char* msg) {
    if (s.empty()) throw std::invalid_argument(msg);
}

Person::Person(std::string id, std::string name, std::string phone, Role role)
    : id_(std::move(id)), fullName_(std::move(name)), phone_(std::move(phone)), role_(role) {
    requireNonEmpty(id_, "Person id must not be empty");
    requireNonEmpty(fullName_, "Person name must not be empty");
}

void Person::changePhone(const std::string& newPhone) {
    requireNonEmpty(newPhone, "Phone must not be empty");
    phone_ = newPhone;
}

std::vector<std::string> Person::toCsvRow() const {
    return { "Person", id_, fullName_, phone_, toString(role_) };
}
Person Person::fromCsvRow(const std::vector<std::string>& r) {
    // r[0]=type
    return Person(r.at(1), r.at(2), r.at(3),
                  r.at(4)=="Admin"?Role::Admin : r.at(4)=="Staff"?Role::Staff : r.at(4)=="Worker"?Role::Worker : Role::Student);
}

Student::Student(std::string id, std::string name, std::string phone, std::string dept, int year)
    : Person(std::move(id), std::move(name), std::move(phone), Role::Student),
      department_(std::move(dept)), year_(year) {
    requireNonEmpty(department_, "Department must not be empty");
    if (year_ < 1 || year_ > 7) throw std::invalid_argument("Year must be 1..7");
}
std::vector<std::string> Student::toCsvRow() const {
    return { "Student", id(), fullName(), phone(), department_, std::to_string(year_) };
}
Student Student::fromCsvRow(const std::vector<std::string>& r) {
    return Student(r.at(1), r.at(2), r.at(3), r.at(4), std::stoi(r.at(5)));
}

Staff::Staff(std::string id, std::string name, std::string phone, std::string office)
    : Person(std::move(id), std::move(name), std::move(phone), Role::Staff),
      office_(std::move(office)) {
    requireNonEmpty(office_, "Office must not be empty");
}
std::vector<std::string> Staff::toCsvRow() const {
    return { "Staff", id(), fullName(), phone(), office_ };
}
Staff Staff::fromCsvRow(const std::vector<std::string>& r) {
    return Staff(r.at(1), r.at(2), r.at(3), r.at(4));
}

Worker::Worker(std::string id, std::string name, std::string phone, std::vector<Skill> skills)
    : Person(std::move(id), std::move(name), std::move(phone), Role::Worker),
      skills_(std::move(skills)) {
    if (skills_.empty()) throw std::invalid_argument("Worker must have at least one skill");
}
bool Worker::hasSkill(Skill s) const {
    for (auto x: skills_) if (x==s) return true;
    return false;
}
void Worker::incrementLoad() { ++activeLoad_; }
void Worker::decrementLoad() { if (activeLoad_>0) --activeLoad_; }

std::vector<std::string> Worker::toCsvRow() const {
    std::ostringstream oss;
    for (size_t i=0;i<skills_.size();++i) {
        if (i) oss << "|";
        oss << toString(skills_[i]);
    }
    return { "Worker", id(), fullName(), phone(), oss.str(), std::to_string(activeLoad_) };
}
static Skill parseSkill(const std::string& s) {
    if (s=="Plumbing") return Skill::Plumbing;
    if (s=="Electrical") return Skill::Electrical;
    if (s=="Network") return Skill::Network;
    if (s=="Carpentry") return Skill::Carpentry;
    if (s=="Kitchen") return Skill::Kitchen;
    return Skill::LibrarySystem;
}
Worker Worker::fromCsvRow(const std::vector<std::string>& r) {
    std::vector<Skill> skills;
    std::string list = r.at(4);
    std::string cur;
    for (char c: list) {
        if (c=='|') { skills.push_back(parseSkill(cur)); cur.clear(); }
        else cur.push_back(c);
    }
    if (!cur.empty()) skills.push_back(parseSkill(cur));
    Worker w(r.at(1), r.at(2), r.at(3), skills);
    // load from r.at(5)
    return w;
}

// -------- UserAccount --------
UserAccount::UserAccount(std::string id, std::string username, std::string passwordHash, Role role,
                         std::unordered_set<Permission> perms)
    : id_(std::move(id)), username_(std::move(username)), passwordHash_(std::move(passwordHash)),
      role_(role), perms_(std::move(perms)) {
    requireNonEmpty(id_, "Account id empty");
    requireNonEmpty(username_, "Username empty");
    requireNonEmpty(passwordHash_, "Password hash empty");
}

bool UserAccount::has(Permission p) const { return perms_.count(p) != 0; }

std::string UserAccount::hashPassword(const std::string& raw) {
    // For learning/demo: std::hash. In production use bcrypt/argon2.
    std::size_t h = std::hash<std::string>{}(raw);
    return std::to_string(h);
}
bool UserAccount::checkPassword(const std::string& rawPassword) const {
    return hashPassword(rawPassword) == passwordHash_;
}

std::unordered_set<Permission> UserAccount::defaultPerms(Role r) {
    switch (r) {
        case Role::Student:
            return { Permission::CreateRequest };
        case Role::Staff:
            return { Permission::CreateRequest, Permission::ViewAllRequests };
        case Role::Worker:
            return { Permission::CloseRequest, Permission::ViewAllRequests };
        case Role::Admin:
            return { Permission::CreateRequest, Permission::ViewAllRequests,
                     Permission::AssignWorker, Permission::CloseRequest,
                     Permission::ViewAudit, Permission::ViewReports };
    }
    return {};
}

std::vector<std::string> UserAccount::toCsvRow() const {
    // store perms as "CreateRequest|AssignWorker|..."
    std::ostringstream oss;
    bool first=true;
    for (auto p: perms_) {
        if (!first) oss << "|";
        first=false;
        switch (p) {
            case Permission::CreateRequest: oss<<"CreateRequest"; break;
            case Permission::ViewAllRequests: oss<<"ViewAllRequests"; break;
            case Permission::AssignWorker: oss<<"AssignWorker"; break;
            case Permission::CloseRequest: oss<<"CloseRequest"; break;
            case Permission::ViewAudit: oss<<"ViewAudit"; break;
            case Permission::ViewReports: oss<<"ViewReports"; break;
        }
    }
    return { "Account", id_, username_, passwordHash_, toString(role_), oss.str() };
}

static Permission parsePerm(const std::string& s) {
    if (s=="CreateRequest") return Permission::CreateRequest;
    if (s=="ViewAllRequests") return Permission::ViewAllRequests;
    if (s=="AssignWorker") return Permission::AssignWorker;
    if (s=="CloseRequest") return Permission::CloseRequest;
    if (s=="ViewAudit") return Permission::ViewAudit;
    return Permission::ViewReports;
}

UserAccount UserAccount::fromCsvRow(const std::vector<std::string>& r) {
    Role role = r.at(4)=="Admin"?Role::Admin : r.at(4)=="Staff"?Role::Staff : r.at(4)=="Worker"?Role::Worker : Role::Student;
    std::unordered_set<Permission> perms;
    std::string list = r.at(5);
    std::string cur;
    for (char c: list) {
        if (c=='|') { perms.insert(parsePerm(cur)); cur.clear(); }
        else cur.push_back(c);
    }
    if (!cur.empty()) perms.insert(parsePerm(cur));
    return UserAccount(r.at(1), r.at(2), r.at(3), role, perms);
}
