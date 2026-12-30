/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file ITransaction.hpp
 * @brief Database transaction handle.
 */
#pragma once

namespace tools::design::db
{

/** @brief Abstract database transaction supporting explicit commit and rollback. */
class ITransaction
{
public:
    virtual ~ITransaction() = default;

    /** @brief commit. */
    virtual void commit()   = 0;
    /** @brief rollback. */
    virtual void rollback() = 0;

    /** @brief isOpen. */
    [[nodiscard]] virtual bool isOpen() const = 0;
};

} // namespace tools::design::db
