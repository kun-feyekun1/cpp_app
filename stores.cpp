#include "stores.h"
#include <sstream>
#include <stdexcept>
#include <algorithm>

// ---- CSV escaping rules ----
// - if field has comma, quote, or newline => wrap in quotes
// - inside quotes, " becomes ""
std::string csvEscape(const std::string& s) {
    bool needQuotes = false;
    for (char c: s) {
        if (c==',' || c=='"' || c=='\n' || c=='\r') { needQuotes = true; break; }
    }
    if (!needQuotes) return s;

    std::string out;
    out.push_back('"');
    for (char c: s) {
        if (c=='"') out += "\"\"";
        else out.push_back(c);
    }
    out.push_back('"');
    return out;
}

std::string csvJoinRow(const std::vector<std::string>& cols) {
    std::ostringstream oss;
    for (size_t i=0;i<cols.size();++i) {
        if (i) oss << ",";
        oss << csvEscape(cols[i]);
    }
    return oss.str();
}

std::vector<std::string> csvSplitRow(const std::string& line) {
    std::vector<std::string> cols;
    std::string cur;
    bool inQuotes=false;

    for (size_t i=0;i<line.size();++i) {
        char c=line[i];
        if (inQuotes) {
            if (c=='"') {
                // check escaped quote
                if (i+1<line.size() && line[i+1]=='"') {
                    cur.push_back('"');
                    ++i;
                } else {
                    inQuotes=false;
                }
            } else {
                cur.push_back(c);
            }
        } else {
            if (c==',') {
                cols.push_back(cur);
                cur.clear();
            } else if (c=='"') {
                inQuotes=true;
            } else {
                cur.push_back(c);
            }
        }
    }
    cols.push_back(cur);
    return cols;
}

// ---- AccountStore ----
AccountStore::AccountStore(std::string path) : path_(std::move(path)) {}

void AccountStore::load() {
    byId_.clear();
    std::ifstream in(path_);
    if (!in.good()) return;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        auto cols = csvSplitRow(line);
        if (cols.size() < 6) continue;
        auto acc = UserAccount::fromCsvRow(cols);
        byId_[acc.id()] = acc;
    }
}
void AccountStore::save() const {
    std::ofstream out(path_, std::ios::trunc);
    for (const auto& kv: byId_) {
        out << csvJoinRow(kv.second.toCsvRow()) << "\n";
    }
}
void AccountStore::upsert(const UserAccount& item) { byId_[item.id()] = item; }
std::optional<UserAccount> AccountStore::getById(const std::string& id) const {
    auto it = byId_.find(id);
    if (it==byId_.end()) return std::nullopt;
    return it->second;
}
std::optional<UserAccount> AccountStore::getByUsername(const std::string& username) const {
    for (const auto& kv: byId_) {
        if (kv.second.username() == username) return kv.second;
    }
    return std::nullopt;
}
std::vector<UserAccount> AccountStore::getAll() const {
    std::vector<UserAccount> v;
    v.reserve(byId_.size());
    for (auto& kv: byId_) v.push_back(kv.second);
    return v;
}
void AccountStore::remove(const std::string& id) { byId_.erase(id); }

// ---- WorkerStore ----
WorkerStore::WorkerStore(std::string path) : path_(std::move(path)) {}
void WorkerStore::load() {
    byId_.clear();
    std::ifstream in(path_);
    if (!in.good()) return;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        auto cols = csvSplitRow(line);
        if (cols.size() < 6) continue;
        auto w = Worker::fromCsvRow(cols);
        byId_[w.id()] = w;
    }
}
void WorkerStore::save() const {
    std::ofstream out(path_, std::ios::trunc);
    for (const auto& kv: byId_) {
        out << csvJoinRow(kv.second.toCsvRow()) << "\n";
    }
}
void WorkerStore::upsert(const Worker& item) { byId_[item.id()] = item; }
std::optional<Worker> WorkerStore::getById(const std::string& id) const {
    auto it = byId_.find(id);
    if (it==byId_.end()) return std::nullopt;
    return it->second;
}
std::vector<Worker> WorkerStore::getAll() const {
    std::vector<Worker> v;
    for (auto& kv: byId_) v.push_back(kv.second);
    return v;
}
void WorkerStore::remove(const std::string& id) { byId_.erase(id); }

// ---- RequestStore ----
RequestStore::RequestStore(std::string path) : path_(std::move(path)) {}

void RequestStore::load() {
    items_.clear();
    std::ifstream in(path_);
    if (!in.good()) return;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        auto cols = csvSplitRow(line);
        if (cols.size() < 9) continue;
        items_.push_back(Request::fromCsvRow(cols));
    }
}
void RequestStore::save() const {
    std::ofstream out(path_, std::ios::trunc);
    for (const auto& p : items_) {
        out << csvJoinRow(p->toCsvRow()) << "\n";
    }
}
Request* RequestStore::findMutableById(const std::string& id) {
    for (auto& p: items_) if (p->id()==id) return p.get();
    return nullptr;
}
void RequestStore::add(std::unique_ptr<Request> r) {
    items_.push_back(std::move(r));
}
void RequestStore::remove(const std::string& id) {
    items_.erase(std::remove_if(items_.begin(), items_.end(),
                                [&](const std::unique_ptr<Request>& p){ return p->id()==id; }),
                 items_.end());
}

static bool containsICase(const std::string& hay, const std::string& needle) {
    if (needle.empty()) return true;
    auto lower = [](unsigned char c){ return std::tolower(c); };
    std::string H(hay.size(),' '), N(needle.size(),' ');
    std::transform(hay.begin(), hay.end(), H.begin(), lower);
    std::transform(needle.begin(), needle.end(), N.begin(), lower);
    return H.find(N) != std::string::npos;
}

std::vector<const Request*> RequestStore::filter(const RequestFilter& f) const {
    std::vector<const Request*> out;
    for (const auto& p: items_) {
        const Request& r = *p;
        if (f.status && r.status() != *f.status) continue;
        if (f.type && r.typeName() != *f.type) continue;
        if (f.createdById && r.createdById() != *f.createdById) continue;
        if (f.fromUnix && r.createdAt().unixSeconds < *f.fromUnix) continue;
        if (f.toUnix && r.createdAt().unixSeconds > *f.toUnix) continue;

        if (!containsICase(r.title(), f.containsText) &&
            !containsICase(r.description(), f.containsText)) continue;

        out.push_back(&r);
    }
    return out;
}

// ---- Audit ----
CsvAuditLogger::CsvAuditLogger(std::string path) : path_(std::move(path)) {}

void CsvAuditLogger::logEvent(const std::string& actorId,
                              const std::string& action,
                              const std::string& targetId,
                              const std::string& details) {
    std::ofstream out(path_, std::ios::app);
    DateTime t = DateTime::now();
    out << csvJoinRow({ std::to_string(t.unixSeconds), actorId, action, targetId, details }) << "\n";
}
std::vector<std::vector<std::string>> CsvAuditLogger::readAllRaw() const {
    std::vector<std::vector<std::string>> rows;
    std::ifstream in(path_);
    if (!in.good()) return rows;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        rows.push_back(csvSplitRow(line));
    }
    return rows;
}
