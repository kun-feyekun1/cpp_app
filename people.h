#pragma once
#include "interfaces.h"
#include <string>
#include <vector>
#include <unordered_set>

// ===================
//  Encapsulation:
//  - private fields
//  - public getters + safe methods
// ===================

class Person : public IHasId, public ICsvSerializable {
private:
    std::string id_;
    std::string fullName_;
    std::string phone_;
    Role role_;

public:
    Person(std::string id, std::string name, std::string phone, Role role);

    std::string id() const override { return id_; }
    const std::string& fullName() const { return fullName_; }
    const std::string& phone() const { return phone_; }
    Role role() const { return role_; }

    void changePhone(const std::string& newPhone); // validated update

    // Polymorphic serialization for base class row
    std::vector<std::string> toCsvRow() const override;
    static Person fromCsvRow(const std::vector<std::string>& r);
};

// Inheritance: Person -> Student
class Student : public Person {
private:
    std::string department_;
    int year_;

public:
    Student(std::string id, std::string name, std::string phone, std::string dept, int year);

    const std::string& department() const { return department_; }
    int year() const { return year_; }

    std::vector<std::string> toCsvRow() const override;
    static Student fromCsvRow(const std::vector<std::string>& r);
};

// Inheritance: Person -> Staff (AAU staff)
class Staff : public Person {
private:
    std::string office_;
public:
    Staff(std::string id, std::string name, std::string phone, std::string office);

    const std::string& office() const { return office_; }
    std::vector<std::string> toCsvRow() const override;
    static Staff fromCsvRow(const std::vector<std::string>& r);
};

// Inheritance: Person -> Worker (maintenance / IT / etc.)
class Worker : public Person {
private:
    std::vector<Skill> skills_;
    int activeLoad_ = 0; // number of assigned open tasks

public:
    Worker(std::string id, std::string name, std::string phone, std::vector<Skill> skills);

    const std::vector<Skill>& skills() const { return skills_; }
    bool hasSkill(Skill s) const;
    int activeLoad() const { return activeLoad_; }

    void incrementLoad();
    void decrementLoad();

    std::vector<std::string> toCsvRow() const override;
    static Worker fromCsvRow(const std::vector<std::string>& r);
};

// ===================
// Authentication user account (separate from Person)
// ===================
class UserAccount : public IHasId, public ICsvSerializable {
private:
    std::string id_;
    std::string username_;
    std::string passwordHash_;
    Role role_;
    std::unordered_set<Permission> perms_;

public:
    UserAccount(std::string id,
                std::string username,
                std::string passwordHash,
                Role role,
                std::unordered_set<Permission> perms);

    std::string id() const override { return id_; }
    const std::string& username() const { return username_; }
    Role role() const { return role_; }

    bool has(Permission p) const;
    bool checkPassword(const std::string& rawPassword) const;

    std::vector<std::string> toCsvRow() const override;
    static UserAccount fromCsvRow(const std::vector<std::string>& r);

    static std::string hashPassword(const std::string& raw);
    static std::unordered_set<Permission> defaultPerms(Role r);
};
