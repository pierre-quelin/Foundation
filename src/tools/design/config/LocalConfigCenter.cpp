/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "tools/design/config/LocalConfigCenter.hpp"

#include "tools/design/config/SchemaValidator.hpp"

#include <fstream>
#include <iterator>
#include <sstream>
#include <stdexcept>

namespace tools::design::config
{

LocalConfigCenter::LocalConfigCenter(util::json::Json root) : _root(std::move(root))
{
    if (!_root.is_object() && !_root.is_array())
    {
        throw std::runtime_error("LocalConfigCenter: root JSON must be an object or array");
    }
}

Node LocalConfigCenter::root()
{
    return Node(&_root, "", &_mutex);
}

Node LocalConfigCenter::root() const
{
    return Node(const_cast<util::json::Json*>(&_root), "", const_cast<os::sync::SemM*>(&_mutex));
}

std::string LocalConfigCenter::toJsonString() const
{
    const std::lock_guard<os::sync::SemM> lock(_mutex);
    return _root.dump(3);
}

void LocalConfigCenter::save(const std::filesystem::path& path) const
{
    const std::lock_guard<os::sync::SemM> lock(_mutex);
    std::ofstream out(path, std::ios::binary);
    if (!out)
    {
        throw std::runtime_error("LocalConfigCenter::save: cannot open " + path.string());
    }
    out << _root.dump(3);
}

namespace
{

[[nodiscard]] util::json::Json parseJson(std::string_view text, const char* context)
{
    try
    {
        return util::json::Json::parse(text);
    }
    catch (const util::json::Json::parse_error& ex)
    {
        std::ostringstream msg;
        msg << context << ": JSON parse error at byte " << ex.byte << ": " << ex.what();
        throw std::runtime_error(msg.str());
    }
}

[[nodiscard]] std::string readFile(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
    {
        throw std::runtime_error("config: cannot open " + path.string());
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

} // namespace

/** @brief createLocal. */
ConfigCenterPtr createLocal(const std::filesystem::path& path)
{
    util::json::Json doc = parseJson(readFile(path), path.string().c_str());
    if (doc.is_object())
    {
        SchemaValidationOptions opts;
        opts.filePath = path.string();
        validateJsonSchemaOrThrow(doc, defaultConfigSchema(), opts);
    }
    return std::make_shared<LocalConfigCenter>(std::move(doc));
}

/** @brief createLocal. */
ConfigCenterPtr createLocal(const std::filesystem::path& path,
                            const util::json::Json& schema,
                            const std::unordered_set<std::string>& allowedInstanceOf)
{
    util::json::Json doc = parseJson(readFile(path), path.string().c_str());
    SchemaValidationOptions opts;
    opts.filePath          = path.string();
    opts.allowedInstanceOf = allowedInstanceOf;
    validateJsonSchemaOrThrow(doc, schema, opts);
    return std::make_shared<LocalConfigCenter>(std::move(doc));
}

/** @brief createLocalFromString. */
ConfigCenterPtr createLocalFromString(std::string_view json)
{
    util::json::Json doc = parseJson(json, "config::createLocalFromString");
    if (doc.is_object())
    {
        SchemaValidationOptions opts;
        opts.filePath = "<string>";
        validateJsonSchemaOrThrow(doc, defaultConfigSchema(), opts);
    }
    return std::make_shared<LocalConfigCenter>(std::move(doc));
}

/** @brief createLocalFromString. */
ConfigCenterPtr createLocalFromString(std::string_view json,
                                      const util::json::Json& schema,
                                      const std::unordered_set<std::string>& allowedInstanceOf)
{
    util::json::Json doc = parseJson(json, "config::createLocalFromString");
    SchemaValidationOptions opts;
    opts.filePath          = "<string>";
    opts.allowedInstanceOf = allowedInstanceOf;
    validateJsonSchemaOrThrow(doc, schema, opts);
    return std::make_shared<LocalConfigCenter>(std::move(doc));
}

} // namespace tools::design::config
