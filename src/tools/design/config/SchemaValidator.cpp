/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "tools/design/config/SchemaValidator.hpp"

#include <fstream>
#include <regex>
#include <sstream>
#include <stdexcept>

namespace tools::design::config
{
namespace
{

using Json = util::json::Json;

std::string escapePointerToken(const std::string& token)
{
    std::string out;
    out.reserve(token.size());
    for (char ch : token)
    {
        if (ch == '~')
        {
            out += "~0";
        }
        else if (ch == '/')
        {
            out += "~1";
        }
        else
        {
            out.push_back(ch);
        }
    }
    return out;
}

std::string childPointer(const std::string& base, const std::string& token)
{
    return base + "/" + escapePointerToken(token);
}

std::string jsonTypeName(const Json& value)
{
    if (value.is_object())
    {
        return "object";
    }
    if (value.is_array())
    {
        return "array";
    }
    if (value.is_string())
    {
        return "string";
    }
    if (value.is_boolean())
    {
        return "boolean";
    }
    if (value.is_number_integer() || value.is_number_unsigned())
    {
        return "integer";
    }
    if (value.is_number_float())
    {
        return "number";
    }
    return "null";
}

bool matchesType(const Json& value, const std::string& expected)
{
    if (expected == "object")
    {
        return value.is_object();
    }
    if (expected == "array")
    {
        return value.is_array();
    }
    if (expected == "string")
    {
        return value.is_string();
    }
    if (expected == "boolean")
    {
        return value.is_boolean();
    }
    if (expected == "integer")
    {
        return value.is_number_integer() || value.is_number_unsigned();
    }
    if (expected == "number")
    {
        return value.is_number();
    }
    if (expected == "null")
    {
        return value.is_null();
    }
    return false;
}

const Json* resolveRef(const Json& rootSchema, const std::string& ref)
{
    constexpr const char* Prefix = "#/$defs/";
    if (ref.rfind(Prefix, 0) != 0)
    {
        return nullptr;
    }
    const std::string name = ref.substr(8);
    if (!rootSchema.contains("$defs") || !rootSchema["$defs"].is_object())
    {
        return nullptr;
    }
    const auto& defs = rootSchema["$defs"];
    if (!defs.contains(name))
    {
        return nullptr;
    }
    return &defs[name];
}

void validateNode(const Json& value,
                  const Json& nodeSchema,
                  const Json& rootSchema,
                  const std::string& pointer,
                  const SchemaValidationOptions& options,
                  std::vector<SchemaIssue>& issues)
{
    if (!nodeSchema.is_object())
    {
        return;
    }

    if (nodeSchema.contains("$ref") && nodeSchema["$ref"].is_string())
    {
        const std::string ref = nodeSchema["$ref"].get<std::string>();
        const Json* target    = resolveRef(rootSchema, ref);
        if (target == nullptr)
        {
            issues.push_back({options.filePath, pointer.empty() ? "/" : pointer,
                              "unresolved schema $ref '" + ref + "'"});
            return;
        }
        validateNode(value, *target, rootSchema, pointer, options, issues);
        return;
    }

    if (nodeSchema.contains("anyOf") && nodeSchema["anyOf"].is_array())
    {
        bool matched = false;
        std::vector<SchemaIssue> bestBranchIssues;
        for (const auto& branch : nodeSchema["anyOf"])
        {
            std::vector<SchemaIssue> branchIssues;
            validateNode(value, branch, rootSchema, pointer, options, branchIssues);
            if (branchIssues.empty())
            {
                matched = true;
                break;
            }
            const bool isTypeMismatch =
                branchIssues.size() == 1U &&
                branchIssues[0].pointer == (pointer.empty() ? "/" : pointer) &&
                branchIssues[0].message.rfind("expected type ", 0) == 0;
            if (!isTypeMismatch && bestBranchIssues.empty())
            {
                bestBranchIssues = std::move(branchIssues);
            }
        }
        if (!matched)
        {
            if (!bestBranchIssues.empty())
            {
                issues.insert(issues.end(), bestBranchIssues.begin(), bestBranchIssues.end());
            }
            else
            {
                issues.push_back({options.filePath, pointer.empty() ? "/" : pointer,
                                  "value does not satisfy any schema branch in 'anyOf'"});
            }
        }
        return;
    }

    if (nodeSchema.contains("type") && nodeSchema["type"].is_string())
    {
        const std::string expected = nodeSchema["type"].get<std::string>();
        if (!matchesType(value, expected))
        {
            issues.push_back({options.filePath, pointer.empty() ? "/" : pointer,
                              "expected type '" + expected + "', got '" + jsonTypeName(value) + "'"});
            return;
        }
    }

    if (nodeSchema.contains("enum") && nodeSchema["enum"].is_array())
    {
        bool found = false;
        for (const auto& candidate : nodeSchema["enum"])
        {
            if (candidate == value)
            {
                found = true;
                break;
            }
        }
        if (!found)
        {
            issues.push_back({options.filePath, pointer.empty() ? "/" : pointer,
                              "value " + value.dump() + " is not in allowed enum " + nodeSchema["enum"].dump()});
        }
    }

    if (nodeSchema.contains("pattern") && nodeSchema["pattern"].is_string() && value.is_string())
    {
        const std::string pat = nodeSchema["pattern"].get<std::string>();
        const std::string str = value.get<std::string>();
        if (!std::regex_search(str, std::regex(pat)))
        {
            issues.push_back({options.filePath, pointer.empty() ? "/" : pointer,
                              "string '" + str + "' does not match pattern '" + pat + "'"});
        }
    }

    if (value.is_array() && nodeSchema.contains("items"))
    {
        for (std::size_t i = 0; i < value.size(); ++i)
        {
            validateNode(value[i], nodeSchema["items"], rootSchema,
                         childPointer(pointer, std::to_string(i)), options, issues);
        }
    }

    if (value.is_object())
    {
        if (nodeSchema.contains("required") && nodeSchema["required"].is_array())
        {
            for (const auto& req : nodeSchema["required"])
            {
                if (!req.is_string())
                {
                    continue;
                }
                const std::string key = req.get<std::string>();
                if (!value.contains(key))
                {
                    issues.push_back({options.filePath, childPointer(pointer, key),
                                      "missing required property '" + key + "'"});
                }
            }
        }

        const Json* props =
            (nodeSchema.contains("properties") && nodeSchema["properties"].is_object())
                ? &nodeSchema["properties"]
                : nullptr;

        for (auto it = value.begin(); it != value.end(); ++it)
        {
            const std::string& key = it.key();
            const std::string sub  = childPointer(pointer, key);

            if ((key == "InstanceOf" || key == "Bridged") && it.value().is_string() &&
                !options.allowedInstanceOf.empty())
            {
                const std::string typeName = it.value().get<std::string>();
                if (options.allowedInstanceOf.find(typeName) == options.allowedInstanceOf.end())
                {
                    issues.push_back({options.filePath, sub,
                                      "unauthorized component type '" + typeName + "'"});
                }
            }

            if (props != nullptr && props->contains(key))
            {
                validateNode(it.value(), (*props)[key], rootSchema, sub, options, issues);
            }
            else if (nodeSchema.contains("additionalProperties"))
            {
                const auto& add = nodeSchema["additionalProperties"];
                if (add.is_boolean() && !add.get<bool>())
                {
                    issues.push_back({options.filePath, sub,
                                      "unexpected property '" + key + "'"});
                }
                else if (add.is_object())
                {
                    validateNode(it.value(), add, rootSchema, sub, options, issues);
                }
                else if (add.is_boolean() && add.get<bool>() && it.value().is_object())
                {
                    const Json* comp = resolveRef(rootSchema, "#/$defs/componentNode");
                    if (comp != nullptr)
                    {
                        validateNode(it.value(), *comp, rootSchema, sub, options, issues);
                    }
                }
            }
        }
    }
}

} // namespace

std::string SchemaIssue::format() const
{
    return filePath + ":" + (pointer.empty() ? "/" : pointer) + ": " + message;
}

util::json::Json defaultConfigSchema()
{
    return Json::parse(R"SCHEMA(
{
  "$schema": "https://json-schema.org/draft/2020-12/schema",
  "$id": "https://foundation.local/schemas/foundation-config.schema.json",
  "title": "Foundation Application Configuration",
  "type": "object",
  "properties": {
    "GlobalObjects": {
      "anyOf": [
        {
          "type": "array",
          "items": {
            "type": "object",
            "required": ["Item"],
            "properties": {
              "Item": { "type": "string" },
              "Comment": { "type": "string" }
            },
            "additionalProperties": false
          }
        },
        {
          "$ref": "#/$defs/componentNode"
        }
      ]
    }
  },
  "additionalProperties": true,
  "$defs": {
    "qualifiedType": {
      "type": "string",
      "pattern": "^[A-Za-z_][A-Za-z0-9_.:]*$"
    },
    "logLevel": {
      "type": "string",
      "enum": ["TRACE", "DEBUG", "INFO", "WARNING", "ERROR", "CRITICAL", "OFF"]
    },
    "componentNode": {
      "type": "object",
      "properties": {
        "InstanceOf": { "$ref": "#/$defs/qualifiedType" },
        "Bridged": { "$ref": "#/$defs/qualifiedType" },
        "LogLevel": { "$ref": "#/$defs/logLevel" },
        "Comment": { "type": "string" },
        "Objects": {
          "type": "object",
          "additionalProperties": { "$ref": "#/$defs/componentNode" }
        },
        "Platform": {
          "type": "object",
          "additionalProperties": { "$ref": "#/$defs/platformOverlay" }
        }
      },
      "additionalProperties": true
    },
    "platformOverlay": {
      "anyOf": [
        {
          "type": "object",
          "properties": {
            "InstanceOf": { "$ref": "#/$defs/qualifiedType" },
            "Bridged": { "$ref": "#/$defs/qualifiedType" },
            "LogLevel": { "$ref": "#/$defs/logLevel" },
            "Comment": { "type": "string" },
            "Objects": {
              "type": "object",
              "additionalProperties": { "$ref": "#/$defs/componentNode" }
            }
          },
          "additionalProperties": true
        },
        {
          "type": "array"
        }
      ]
    }
  }
}
)SCHEMA");
}

std::vector<SchemaIssue> validateJsonSchema(
    const util::json::Json& document,
    const util::json::Json& schema,
    const SchemaValidationOptions& options)
{
    std::vector<SchemaIssue> issues;
    validateNode(document, schema, schema, "", options, issues);
    return issues;
}

void validateJsonSchemaOrThrow(
    const util::json::Json& document,
    const util::json::Json& schema,
    const SchemaValidationOptions& options)
{
    const auto issues = validateJsonSchema(document, schema, options);
    if (issues.empty())
    {
        return;
    }
    std::ostringstream oss;
    oss << "JSON Schema validation failed (" << issues.size() << " issue(s)):";
    for (const auto& issue : issues)
    {
        oss << "\n  - " << issue.format();
    }
    throw std::runtime_error(oss.str());
}

util::json::Json loadValidatedJsonFile(
    const std::filesystem::path& path,
    const util::json::Json& schema,
    const std::unordered_set<std::string>& allowedInstanceOf)
{
    std::ifstream ifs(path);
    if (!ifs.is_open())
    {
        throw std::runtime_error("config: cannot open file '" + path.string() + "'");
    }
    Json doc;
    ifs >> doc;
    SchemaValidationOptions opts;
    opts.filePath          = path.string();
    opts.allowedInstanceOf = allowedInstanceOf;
    validateJsonSchemaOrThrow(doc, schema, opts);
    return doc;
}

} // namespace tools::design::config
