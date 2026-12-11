/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "tools/design/signal/Signal.hpp"

#include <boost/test/unit_test.hpp>

namespace
{

using tools::design::signal::Connection;
using tools::design::signal::ScopedConnection;
using tools::design::signal::Signal;

} // namespace

BOOST_AUTO_TEST_SUITE(signal_suite)

BOOST_AUTO_TEST_CASE(signal_connect_emit_and_disconnect)
{
    Signal<void(int)> sig;
    int sum = 0;

    Connection c1 = sig.connect([&sum](int v) { sum += v; });
    sig.connect([&sum](int v) { sum += v * 2; });

    sig(5);
    BOOST_CHECK_EQUAL(sum, 15);

    c1.disconnect();
    sig(5);
    BOOST_CHECK_EQUAL(sum, 25);
}

BOOST_AUTO_TEST_CASE(signal_scoped_connection_auto_disconnects)
{
    Signal<void(int)> sig;
    int calls = 0;

    {
        ScopedConnection scoped(sig.connect([&calls](int) { ++calls; }));
        sig(1);
        BOOST_CHECK_EQUAL(calls, 1);
    }

    sig(1);
    BOOST_CHECK_EQUAL(calls, 1);
}

BOOST_AUTO_TEST_SUITE_END()
