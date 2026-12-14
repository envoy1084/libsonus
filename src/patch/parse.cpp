#include "document.hpp"
#include <algorithm>
#include <charconv>
#include <cstddef>
#include <nlohmann/json.hpp>
#include <sonus/patch/reader.hpp>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace sonus::patch_detail
{
std::string child(std::string parent, std::string_view key)
{
    constexpr std::size_t cap = 192;
    auto path = std::move(parent);
    path += '/';
    for (char ch : key)
    {
        if (path.size() >= cap)
            break;
        if (ch == '/')
            path += "~1";
        else if (ch == '~')
            path += "~0";
        else if (ch < ' ' || ch > '~')
            path += '?';
        else
            path += ch;
    }
    if (path.size() > cap)
        path.resize(cap);
    return path;
}

[[noreturn]] void reject(PatchError code, std::string path, std::string message)
{
    throw Rejection({code, std::move(path), std::move(message)});
}

namespace
{
// Each parent stays unchanged while its last child is open, so value pointers
// remain valid even when an array grows between children.
class Events final : public nlohmann::json_sax<Json>
{
    struct Frame
    {
        Json *container;
        std::string path;
        std::string key;
    };
    PatchLimits limits_;
    std::size_t count_{};
    std::vector<Frame> stack_;

    std::string path() const
    {
        if (stack_.empty())
            return {};
        const auto &frame = stack_.back();
        return child(frame.path, frame.container->is_array() ? std::to_string(frame.container->size()) : frame.key);
    }
    void check_string(std::string_view value) const
    {
        if (value.size() > limits_.string_bytes)
            reject(PatchError::limit, path(), "String exceeds the UTF-8 byte limit");
    }
    Json *add(Json value)
    {
        if (++count_ > limits_.values)
            reject(PatchError::limit, path(), "Too many JSON values");
        if (stack_.empty())
        {
            root = std::move(value);
            return &root;
        }
        auto &top = stack_.back();
        auto &parent = *top.container;
        if (parent.is_array())
        {
            if ((top.path == "/nodes" && parent.size() >= limits_.nodes) ||
                (top.path == "/connections" && parent.size() >= limits_.connections))
                reject(PatchError::limit, path(), "Too many patch entries");
            parent.push_back(std::move(value));
            return &parent.back();
        }
        auto &target = parent[top.key];
        target = std::move(value);
        return &target;
    }
    bool open(Json container)
    {
        if (stack_.size() >= std::min<std::size_t>(limits_.depth, 64))
            reject(PatchError::limit, path(), "Nesting limit exceeded");
        auto location = path();
        auto *node = add(std::move(container));
        stack_.push_back({node, std::move(location), {}});
        return true;
    }

  public:
    Json root;
    explicit Events(PatchLimits limits) : limits_(limits)
    {
    }
    bool null() override
    {
        add(nullptr);
        return true;
    }
    bool boolean(bool value) override
    {
        add(value);
        return true;
    }
    bool number_integer(number_integer_t value) override
    {
        add(value);
        return true;
    }
    bool number_unsigned(number_unsigned_t value) override
    {
        add(value);
        return true;
    }
    bool number_float(number_float_t value, const string_t &token) override
    {
        // The lexer promotes overflowing integers and can silently underflow tiny decimals.
        double checked{};
        if (token.find_first_of(".eE") == std::string::npos ||
            std::from_chars(token.data(), token.data() + token.size(), checked).ec != std::errc{})
            reject(PatchError::invalid_number, path(), "Number outside the supported domain");
        add(value);
        return true;
    }
    bool string(string_t &value) override
    {
        check_string(value);
        add(std::move(value));
        return true;
    }
    bool binary(binary_t &) override
    {
        return false;
    }
    bool start_object(std::size_t) override
    {
        return open(Json::object());
    }
    bool start_array(std::size_t) override
    {
        return open(Json::array());
    }
    bool key(string_t &value) override
    {
        auto &top = stack_.back();
        top.key = std::move(value);
        check_string(top.key);
        if (top.container->contains(top.key))
            reject(PatchError::duplicate_key, path(), "Duplicate object key");
        return true;
    }
    bool end_object() override
    {
        stack_.pop_back();
        return true;
    }
    bool end_array() override
    {
        stack_.pop_back();
        return true;
    }
    bool parse_error(std::size_t position, const std::string &, const nlohmann::detail::exception &error) override
    {
        reject(error.id == 406 ? PatchError::invalid_number : PatchError::syntax, path(),
               "Invalid JSON at byte " + std::to_string(position));
    }
};
} // namespace
Json parse(std::string_view document, const PatchLimits &limits)
{
    if (document.size() > std::min(limits.bytes, max_document_bytes))
        reject(PatchError::limit, {}, "Document exceeds byte limit");
    if (document.empty() || document.find('\0') != std::string_view::npos)
        reject(PatchError::syntax, {}, "Empty document or raw NUL");
    Events events(limits);
    if (!Json::sax_parse(document.begin(), document.end(), &events))
        reject(PatchError::syntax, {}, "Invalid JSON");
    return std::move(events.root);
}
} // namespace sonus::patch_detail
