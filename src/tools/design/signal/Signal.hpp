/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file Signal.hpp
 * @brief boost::signals2::signal facade
 */
#pragma once

#include <boost/signals2.hpp>

namespace tools
{
namespace design
{
namespace signal
{
template <typename Signature>
/** @brief Signal. */
using Signal = boost::signals2::signal<Signature>;

/** @brief Connection. */
using Connection = boost::signals2::connection;

/** @brief ScopedConnection. */
using ScopedConnection = boost::signals2::scoped_connection;
} // namespace signal
} // namespace design
} // namespace tools
