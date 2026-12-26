/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file SmartCardReaderFactory.hpp
 * @brief OS-agnostic factory creating the platform @ref os::smartcard::ISmartCardReader backend.
 */
#pragma once

#include "os/smartcard/ISmartCardReader.hpp"

#include <memory>

namespace os::smartcard
{

/**
 * @brief Instantiate the native smart card reader backend for the current OS.
 *
 * - Windows: @c WinSCardReader (PC/SC @c winscard.lib)
 * - Linux: @c CcidReader (USB CCID over @c libusb-1.0)
 */
[[nodiscard]] std::unique_ptr<ISmartCardReader> makeSmartCardReader();

} // namespace os::smartcard
