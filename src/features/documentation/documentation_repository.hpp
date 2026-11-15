#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace website {

struct DocumentationArticle {
    std::string version;
    std::string slug;   // Empty for the root README.md.
    std::string section;
    std::string title;
    std::string excerpt;
    std::string markdown;
    std::string sourcePath;
    std::string html;
    std::string htmlDe;
};

class DocumentationRepository final {
public:
    DocumentationRepository(std::filesystem::path root, std::string currentVersion);

    const DocumentationArticle* find(std::string_view version,
                                     std::string_view slug) const;
    std::vector<const DocumentationArticle*> search(std::string_view version,
                                                     std::string_view query,
                                                     std::size_t limit = 30) const;
    std::vector<const DocumentationArticle*> articles(std::string_view version) const;
    const std::vector<std::string>& versions() const noexcept { return versions_; }
    const std::string& currentVersion() const noexcept { return currentVersion_; }
    bool hasVersion(std::string_view version) const;
    static bool validSlug(std::string_view slug);
    static std::string route(std::string_view version, std::string_view slug,
                             bool german);

private:
    std::string currentVersion_;
    std::vector<std::string> versions_;
    std::map<std::string, DocumentationArticle> documents_;
};

} // namespace website
