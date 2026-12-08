#pragma once
#include <string>
#include <utility>
#include <vector>

// ---------------------------------------------------------------------------
// ValidationContext — where a section validator reports content errors.
//
// AssetDatabase::finalize() parses every entry, then makes one context per
// parsed entry and passes it to the section's validator
// (void(const T&, ValidationContext&)). error() records the problem as
// "<file>:<id>: <Section>: <message>"; finalize() collects the errors of every
// entry of every section and throws one AssetLoadException listing them all.
// Validators check one entry only. References to other assets are checked
// later (link phase, S19).
// ---------------------------------------------------------------------------
class ValidationContext
{
public:
    ValidationContext(std::string file, std::string section, std::string id)
        : file_(std::move(file)), section_(std::move(section)), id_(std::move(id))
    {
    }

    // Records one problem with the entry. Validators keep going after an
    // error, so one run reports everything wrong with the entry.
    void error(const std::string &message) { errors_.push_back(format(file_, section_, id_, message)); }

    const std::string &file() const { return file_; }
    const std::string &section() const { return section_; }
    const std::string &id() const { return id_; }
    const std::vector<std::string> &errors() const { return errors_; }

    // The one error format, also used for entries that fail to parse.
    static std::string format(const std::string &file, const std::string &section, const std::string &id,
                              const std::string &message)
    {
        return file + ":" + id + ": " + section + ": " + message;
    }

private:
    std::string file_;
    std::string section_;
    std::string id_;
    std::vector<std::string> errors_;
};
