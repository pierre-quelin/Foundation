/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file SchemaValidator.hpp
 * @brief Lightweight JSON Schema validator for Foundation configuration documents.
 */
#pragma once

#include "util/json/Json.hpp"

#include <filesystem>
#include <string>
#include <unordered_set>
#include <vector>

namespace tools::design::config
{

/** @brief Single schema validation violation with file and JSON pointer location. */
struct SchemaIssue
{
    /** @brief filePath. */
    std::string filePath;
    /** @brief pointer. */
    std::string pointer;
    /** @brief message. */
    std::string message;

    /** @brief format. */
    [[nodiscard]] std::string format() const;
};

/** @brief Optional constraints layered on top of a JSON Schema document. */
struct SchemaValidationOptions
{
    /** @brief filePath. */
    std::string filePath{"<memory>"};
    /** @brief allowedInstanceOf. */
    std::unordered_set<std::string> allowedInstanceOf{};
};

/** @brief Built-in base JSON Schema for Foundation configurations and Platform overlays. */
[[nodiscard]] util::json::Json defaultConfigSchema();

/** @brief Validates @p document against @p schema and returns all collected issues. */
[[nodiscard]] std::vector<SchemaIssue> validateJsonSchema(
    const util::json::Json& document,
    const util::json::Json& schema = defaultConfigSchema(),
    const SchemaValidationOptions& options = {});

/** @brief Validates @p document and throws @c std::runtime_error with actionable diagnostics on failure. */
void validateJsonSchemaOrThrow(
    const util::json::Json& document,
    const util::json::Json& schema = defaultConfigSchema(),
    const SchemaValidationOptions& options = {});

/** @brief Loads and validates a JSON file from disk, throwing on syntax or schema errors. */
[[nodiscard]] util::json::Json loadValidatedJsonFile(
    const std::filesystem::path& path,
    const util::json::Json& schema = defaultConfigSchema(),
    const std::unordered_set<std::string>& allowedInstanceOf = {});

} // namespace tools::design::config
