/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "os/env/Env.hpp"

#include <boost/test/unit_test.hpp>

#if defined(_WIN32)
#    ifndef WIN32_LEAN_AND_MEAN
#        define WIN32_LEAN_AND_MEAN
#    endif
#    include <windows.h>
#else
#    include <cstdlib>
#endif

#include <string>
#include <string_view>

namespace
{

void setEnvVar(const char* name, const char* value)
{
#if defined(_WIN32)
    BOOST_REQUIRE(SetEnvironmentVariableA(name, value) != 0);
#else
    BOOST_REQUIRE_EQUAL(::setenv(name, value, 1), 0);
#endif
}

void unsetEnvVar(const char* name)
{
#if defined(_WIN32)
    BOOST_REQUIRE(SetEnvironmentVariableA(name, nullptr) != 0);
#else
    BOOST_REQUIRE_EQUAL(::unsetenv(name), 0);
#endif
}

struct ScopedEnvVar
{
    explicit ScopedEnvVar(const char* varName) : name(varName) { unsetEnvVar(name); }
    ~ScopedEnvVar() { unsetEnvVar(name); }

    ScopedEnvVar(const ScopedEnvVar&)            = delete;
    ScopedEnvVar& operator=(const ScopedEnvVar&) = delete;

    const char* name;
};

} // namespace

BOOST_AUTO_TEST_SUITE(os_env_suite)

BOOST_AUTO_TEST_CASE(missing_and_invalid_names_return_nullopt)
{
    const ScopedEnvVar guard("FOUNDATION_UTEST_ENV_MISSING");

    BOOST_CHECK(!os::env::get("FOUNDATION_UTEST_ENV_MISSING").has_value());
    BOOST_CHECK(!os::env::get("").has_value());
    BOOST_CHECK(!os::env::get(std::string_view("A\0B", 3)).has_value());
}

BOOST_AUTO_TEST_CASE(existing_and_empty_variables)
{
    constexpr const char* VarName = "FOUNDATION_UTEST_ENV_VALUE";
    const ScopedEnvVar guard(VarName);

    setEnvVar(VarName, "foundation_value_42");
    const auto populated = os::env::get(VarName);
    BOOST_REQUIRE(populated.has_value());
    BOOST_CHECK_EQUAL(*populated, "foundation_value_42");

    setEnvVar(VarName, "");
    const auto empty = os::env::get(VarName);
    BOOST_REQUIRE(empty.has_value());
    BOOST_CHECK(empty->empty());

    unsetEnvVar(VarName);
    BOOST_CHECK(!os::env::get(VarName).has_value());
}

BOOST_AUTO_TEST_SUITE_END()
