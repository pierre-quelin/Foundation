/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "util/error/Result.hpp"

#include <boost/test/unit_test.hpp>

#include <cstdint>

namespace
{

enum class SampleError : std::uint8_t
{
    None = 0,
    Timeout,
    IoFailure,
};

} // namespace

BOOST_AUTO_TEST_SUITE(util_error_suite)

BOOST_AUTO_TEST_CASE(default_result_is_ok)
{
    const util::error::Result<int, SampleError> res{42};
    BOOST_CHECK(res.ok());
    BOOST_CHECK(static_cast<bool>(res));
    BOOST_CHECK_EQUAL(res.value, 42);
    BOOST_CHECK(res.error == SampleError::None);
}

BOOST_AUTO_TEST_CASE(io_result_preserves_partial_progress_and_error)
{
    const util::error::IoResult<SampleError> res{5, SampleError::Timeout};
    BOOST_CHECK(!res.ok());
    BOOST_CHECK(!static_cast<bool>(res));
    BOOST_CHECK_EQUAL(res.value, 5U);
    BOOST_CHECK(res.error == SampleError::Timeout);
}

BOOST_AUTO_TEST_SUITE_END()
