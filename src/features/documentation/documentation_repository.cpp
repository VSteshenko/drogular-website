#include "features/documentation/documentation_repository.hpp"

#include <md4c-html.h>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <iterator>
#include <limits>
#include <regex>
#include <stdexcept>
#include <utility>

namespace website {
namespace {

std::string lowercase(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

std::string trim(std::string value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return {};
    }
    return value.substr(first, value.find_last_not_of(" \t\r\n") - first + 1);
}

std::string prettyTitle(std::string slug) {
    if (slug.empty()) {
        return "Documentation";
    }
    const auto slash = slug.rfind('/');
    if (slash != std::string::npos) {
        slug = slug.substr(slash + 1);
    }
    for (auto& c : slug) {
        if (c == '-' || c == '_') {
            c = ' ';
        }
    }
    if (!slug.empty()) {
        slug[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(slug[0])));
    }

    return slug;
}

std::string titleFromMarkdown(std::string_view source, const std::string& fallback) {
    std::size_t pos = 0;
    while (pos < source.size()) {
        const auto end = source.find('\n', pos);
        auto line = trim(std::string(source.substr(pos, end == std::string_view::npos
            ? std::string_view::npos : end - pos)));
        if (line.starts_with("# ")) {
            return trim(line.substr(2));
        }
        if (end == std::string_view::npos) {
            break;
        }
        pos = end + 1;
    }

    return fallback;
}

std::string plainExcerpt(std::string_view markdown) {
    std::string out;
    out.reserve(200);
    bool insideCode = false;
    std::size_t start = 0;
    while (start < markdown.size() && out.size() < 200) {
        const auto end = markdown.find('\n', start);
        auto line = trim(std::string(markdown.substr(start, end == std::string_view::npos
            ? std::string_view::npos
            : end - start)));
        if (line.starts_with("```")) {
            insideCode = !insideCode;
        } else if (!insideCode && !line.empty() && line[0] != '#' && line[0] != '|' &&
                 line[0] != '-' && line[0] != '*' && line[0] != '>' && line[0] != '`'
        ) {
            out += line + " ";
        }
        if (end == std::string_view::npos) {
            break;
        }
        start = end + 1;
    }
    if (out.size() > 190) {
        out.resize(190);
    }
    return trim(out);
}

std::string readFile(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        throw std::runtime_error("Cannot read documentation: " + path.string());
    }
    return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

// Convert relative Markdown links to website URLs before rendering. Non-doc
// assets stay on GitHub at the corresponding pinned tag. Do not resolve paths
// from request input (the on-disk tree is only scanned once at startup).
std::string rewriteLinks(std::string content, const std::string& version,
                         const std::filesystem::path& relativePath, bool german
) {
    static const std::regex link(R"((!?\[[^\]\n]*\]\()([^\s)]+)([^\n)]*\)))");
    const auto rewriteLine = [&](const std::string& lineContent) {
        std::string result;
        auto cursor = lineContent.cbegin();
        std::smatch match;
        while (std::regex_search(cursor, lineContent.cend(), match, link)) {
            result.append(cursor, match[0].first);
            std::string dest = match[2].str();
            const bool image = match[1].str().starts_with("!");
            const auto fragment = dest.find('#');
            const auto suffix = fragment == std::string::npos ? std::string{} : dest.substr(fragment);
            const auto pathPart = fragment == std::string::npos ? dest : dest.substr(0, fragment);
            const auto lowerDest = lowercase(dest);
            if (lowerDest.starts_with("javascript:") || lowerDest.starts_with("data:") ||
                lowerDest.starts_with("vbscript:")
            ) {
                dest = "#";
            } else if (!pathPart.empty() && pathPart[0] != '/' && pathPart[0] != '#' &&
                pathPart.find(':') == std::string::npos
            ) {
                const auto normalized = (relativePath.parent_path() / pathPart).lexically_normal();
                const auto canonical = normalized.generic_string();
                if (!canonical.starts_with("../") && canonical != "..") {
                    if (!image && normalized.extension() == ".md") {
                        auto slug = normalized.generic_string();
                        slug.erase(slug.size() - 3);
                        if (slug == "README") {
                            slug.clear();
                        } else if (slug.ends_with("/README")) {
                            slug.erase(slug.size() - 7);
                        }
                        dest = DocumentationRepository::route(version, slug, german) + suffix;
                    } else if (image) {
                        dest = "https://raw.githubusercontent.com/VSteshenko/drogular/" +
                            version + "/docs/" + canonical + suffix;
                    }
                }
            }
            result += match[1].str() + dest + match[3].str();
            cursor = match[0].second;
        }
        result.append(cursor, lineContent.cend());

        return result;
    };

    // Never rewrite the source inside fenced code blocks: the documentation
    // itself contains snippets of Markdown and relative-link examples.
    std::string output;
    bool fenced = false;
    std::size_t cursor = 0;
    while (cursor < content.size()) {
        const auto end = content.find('\n', cursor);
        const auto lineEnd = end == std::string::npos ? content.size() : end;
        const auto lineContent = content.substr(cursor, lineEnd - cursor);
        const auto stripped = trim(lineContent);
        const bool marker = stripped.starts_with("```") || stripped.starts_with("~~~");
        if (marker) {
            fenced = !fenced;
        }
        output += (fenced || marker) ? lineContent : rewriteLine(lineContent);
        if (end != std::string::npos) {
            output += '\n';
        }
        cursor = end == std::string::npos ? content.size() : end + 1;
    }
    return output;
}

std::string addHeadingAnchors(const std::string& html) {
    // Stable anchor ids for Markdown intra-page links, without changing text.
    static const std::regex heading(R"(<h([1-6])>([\s\S]*?)</h\1>)");
    static const std::regex tag(R"(<[^>]+>)");
    std::map<std::string, int> counts;
    std::string result;
    auto cursor = html.cbegin();
    std::smatch match;
    while (std::regex_search(cursor, html.cend(), match, heading)) {
        result.append(cursor, match[0].first);
        auto plain = std::regex_replace(match[2].str(), tag, "");
        plain = lowercase(std::move(plain));
        std::string id;
        for (unsigned char c : plain) {
            if (std::isalnum(c) || c >= 128 || c == '_' || c == '-') {
                id += static_cast<char>(c);
            } else if (std::isspace(c)) {
                id += '-';
            }
        }
        while (!id.empty() && id.back() == '-') {
            id.pop_back();
        }
        if (id.empty()) {
            id = "section";
        }
        const auto count = counts[id]++;
        if (count > 0) {
            id += '-' + std::to_string(count);
        }
        result += "<h" + match[1].str() + " id=\"" + id + "\">" + match[2].str() +
            "</h" + match[1].str() + ">";
        cursor = match[0].second;
    }
    result.append(cursor, html.cend());

    return result;
}

std::string markdownToHtml(const std::string& markdown) {
    if (markdown.size() > static_cast<std::size_t>(std::numeric_limits<MD_SIZE>::max())) {
        throw std::runtime_error("Markdown document too large");
    }
    std::string html;
    const auto callback = [](const MD_CHAR* text, MD_SIZE size, void* userdata) {
        static_cast<std::string*>(userdata)->append(text, size);
    };

    // Source Markdown is pinned and controlled; raw HTML blocks and inline HTML
    // are nevertheless disabled before inserting the generated HTML into SSR.
    constexpr unsigned flags = MD_DIALECT_GITHUB | MD_FLAG_NOHTMLSPANS | MD_FLAG_NOHTMLBLOCKS;
    if (md_html(markdown.data(), static_cast<MD_SIZE>(markdown.size()),
                callback, &html, flags, 0) != 0
    ) {
        throw std::runtime_error("Markdown rendering failed");
    }

    return addHeadingAnchors(html);
}

std::string docSlug(const std::filesystem::path& relative) {
    auto slug = relative.generic_string();
    if (!slug.ends_with(".md")) {
        return {};
    }
    slug.erase(slug.size() - 3);
    if (slug == "README") {
        return {};
    }
    if (slug.ends_with("/README")) {
        slug.erase(slug.size() - 7);
    }

    return slug;
}

} // namespace

bool DocumentationRepository::validSlug(std::string_view slug) {
    if (slug.empty()) {
        return true;
    }
    if (slug.front() == '/' || slug.back() == '/') {
        return false;
    }

    auto previousSlash = false;
    for (unsigned char c : slug) {
        if (c == '/') {
            if (previousSlash) {
                return false;
            }
            previousSlash = true;
        } else if (std::isalnum(c) || c == '-' || c == '_') {
            previousSlash = false;
        } else {
            return false;
        }
    }

    return true;
}

std::string DocumentationRepository::route(std::string_view version,
                                           std::string_view slug, bool german
) {
    std::string url = german ? "/de/docs/" : "/docs/";
    url += version;
    if (!slug.empty()) {
        url += '/'; url += slug;
    }
    return url;
}

DocumentationRepository::DocumentationRepository(std::filesystem::path root,
                                                 std::string currentVersion)
    : currentVersion_(std::move(currentVersion))
{
    if (!std::filesystem::is_directory(root)) {
        throw std::runtime_error("Documentation snapshot directory does not exist: " + root.string());
    }
    for (const auto& versionEntry : std::filesystem::directory_iterator(root)) {
        if (!versionEntry.is_directory() || versionEntry.is_symlink()) {
            continue;
        }
        const auto version = versionEntry.path().filename().string();
        if (version.empty() || version.front() != 'v') {
            continue;
        }
        versions_.push_back(version);
        for (const auto& entry : std::filesystem::recursive_directory_iterator(versionEntry.path())) {
            if (!entry.is_regular_file() || entry.is_symlink() || entry.path().extension() != ".md") {
                continue;
            }
            const auto relative = std::filesystem::relative(entry.path(), versionEntry.path());
            const auto slug = docSlug(relative);
            if (!validSlug(slug)) {
                continue;
            }
            if (std::filesystem::file_size(entry.path()) > 1024 * 1024) {
                continue;
            }

            auto source = readFile(entry.path());
            DocumentationArticle article;
            article.version = version;
            article.slug = slug;
            article.section = slug.substr(0, slug.find('/'));
            article.title = titleFromMarkdown(source, prettyTitle(slug));
            article.excerpt = plainExcerpt(source);
            article.markdown = source;
            article.sourcePath = relative.generic_string();
            article.html = markdownToHtml(rewriteLinks(source, version, relative, false));
            article.htmlDe = markdownToHtml(rewriteLinks(std::move(source), version, relative, true));
            documents_.emplace(version + ":" + slug, std::move(article));
        }
    }
    std::sort(versions_.begin(), versions_.end(), std::greater<>());
    if (!hasVersion(currentVersion_) || !find(currentVersion_, "")) {
        throw std::runtime_error("No documentation index for pinned Drogular " + currentVersion_);
    }
}

bool DocumentationRepository::hasVersion(std::string_view version) const {
    return std::find(versions_.begin(), versions_.end(), version) != versions_.end();
}

const DocumentationArticle* DocumentationRepository::find(std::string_view version,
                                                           std::string_view slug
) const {
    if (!validSlug(slug)) {
        return nullptr;
    }

    const auto it = documents_.find(std::string(version) + ":" + std::string(slug));
    return it == documents_.end()
        ? nullptr
        : &it->second;
}

std::vector<const DocumentationArticle*> DocumentationRepository::articles(std::string_view version) const {
    std::vector<const DocumentationArticle*> result;
    for (const auto& [key, article] : documents_) {
        if (article.version == version) {
            result.push_back(&article);
        }
    }

    return result;
}

std::vector<const DocumentationArticle*> DocumentationRepository::search(
    std::string_view version, std::string_view query, std::size_t limit) const {
    auto q = lowercase(trim(std::string(query.substr(0, 120))));
    if (q.empty()) {
        return {};
    }

    struct Match { int score; const DocumentationArticle* doc; };
    std::vector<Match> found;
    for (const auto* doc : articles(version)) {
        int score = 0;
        if (lowercase(doc->title).find(q) != std::string::npos) {
            score += 12;
        }
        if (lowercase(doc->slug).find(q) != std::string::npos) {
            score += 7;
        }
        if (lowercase(doc->markdown).find(q) != std::string::npos) {
            score += 1;
        }
        if (score) {
            found.push_back({score, doc});
        }
    }
    std::stable_sort(found.begin(), found.end(), [](auto a, auto b) {
        return a.score > b.score || (a.score == b.score && a.doc->slug < b.doc->slug);
    });

    std::vector<const DocumentationArticle*> result;
    for (std::size_t i = 0; i < std::min(limit, found.size()); ++i) {
        result.push_back(found[i].doc);
    }
    return result;
}

} // namespace website
