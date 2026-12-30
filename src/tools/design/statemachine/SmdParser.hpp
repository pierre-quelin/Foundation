/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file SmdParser.hpp
 * @brief Parser and validator for Foundation state machine design files (@c .smd).
 */
#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace tools::design::statemachine::smd
{

/** @brief Schema. */
inline constexpr std::string_view Schema = "foundation-smd-5";

/** @brief Pseudo-event @c check() — guard evaluation phase. */
inline constexpr std::string_view CheckEvent = "check";

/** @brief TransitionKind. */
enum class TransitionKind
{
    Direct,       /**< @c event → @c to (state change) */
    Internal,     /**< @c event without @c to — internal reaction (stay in state) */
    TriggerCheck, /**< @c event arms a @c check pass */
    OnCheck       /**< guard only — evaluated on @c check */
};

/** @brief Parsed timer request declaration from an SMD state-machine definition. */
struct TimeRequestSpec
{
    /** @brief name. */
    std::string name;
    std::string event;     /**< MSM event posted on expiration — defaults to @c name */
    std::string configKey; /**< optional pilot config key for @c Delay (PascalCase) */
};

/** @brief Callback method reference and virtual/default-no-op flags in an SMD model. */
struct HandlerRef
{
    /** @brief handler. */
    std::string handler;
    /** @brief isVirtual. */
    bool isVirtual{false};
    /** @brief defaultNoOp. */
    bool defaultNoOp{false};
};

/** @brief Parsed state transition (trigger, guard, target, and action) in an SMD model. */
struct Transition
{
    /** @brief kind. */
    TransitionKind kind{TransitionKind::Direct};
    std::string from;      /**< qualified leaf state — e.g. @c Ready_Idle */
    std::string fromLocal; /**< local name for handlers — e.g. @c Idle */
    std::string on; ///< on.
    /** @brief triggerEvent. */
    std::string triggerEvent;
    /** @brief to. */
    std::string to;
    std::string guard; /**< Complete Boolean expression, kept in source order. */
    std::size_t guardGroup{0}; /**< Identifies one source guard expression and its else branch. */
    std::string elseTo; ///< elseTo.
    /** @brief hasAction. */
    bool hasAction{false};
    /** @brief actionVirtual. */
    bool actionVirtual{false};
    /** @brief actionDefaultNoOp. */
    bool actionDefaultNoOp{false};
    /** @brief actionHandler. */
    std::string actionHandler;
};

/** @brief Parsed state node (hierarchy depth, initial flag, and entry/exit hooks). */
struct State
{
    std::string name;            /**< unique id (qualified) — e.g. @c Ready_Idle */
    std::string localName;       /**< local UML name — e.g. @c Idle */
    std::string parentQualified; /**< parent composite, empty at root */
    int depth{0}; ///< depth.
    /** @brief initial. */
    bool initial{false};
    /** @brief isComposite. */
    bool isComposite{false};
    /** @brief hasEntry. */
    bool hasEntry{false};
    /** @brief entryVirtual. */
    bool entryVirtual{false};
    /** @brief entryDefaultNoOp. */
    bool entryDefaultNoOp{false};
    /** @brief hasExit. */
    bool hasExit{false};
    /** @brief exitVirtual. */
    bool exitVirtual{false};
    /** @brief exitDefaultNoOp. */
    bool exitDefaultNoOp{false};
    bool entryCheck{false}; /**< @c entry / ^check — posts @c CheckEvt after entry */
    std::vector<HandlerRef> onEntry; ///< onEntry.
    /** @brief onExit. */
    std::vector<HandlerRef> onExit;
    std::vector<std::string> arm;    /**< @c timeRequests to arm on entry (after handler) */
    std::vector<std::string> cancel; /**< @c timeRequests to cancel on exit (after handler) */
    std::string comment; ///< comment.
};

/** @brief Normalized machine description from a @c .smd file. */
struct Document
{
    /** @brief schema. */
    std::string schema;
    /** @brief machine. */
    std::string machine;
    /** @brief ns. */
    std::string ns;
    /** @brief generator. */
    std::string generator;
    bool smTrace{false};              /**< @c genopt.trace — trace globale machine (pas par état) */
    bool virtualHandlers{false};      /**< @c genopt.virtualHandlers — protected virtual {} handlers */
    std::string stateSignal{"state"}; /**< pilot @c Signal in @c setStateId — default @c state */
    std::string initial; ///< initial.
    std::vector<std::string> events; /**< deduced from transition events */
    std::vector<TimeRequestSpec> timeRequests; ///< timeRequests.
    std::vector<State> states;     /**< leaf states (flattened) */
    std::vector<State> composites; /**< composite states (border entry/exit) */
    std::vector<Transition> transitions; ///< transitions.
    /** @brief Ancestor composite chain per leaf — e.g. @c Ready_Idle → @c ["Ready"]. */
    std::unordered_map<std::string, std::vector<std::string>> compositeChain;
    /** @brief Initial leaf per composite — e.g. @c Ready → @c Ready_Idle. */
    std::unordered_map<std::string, std::string> compositeInitialLeaf;
};

/** @brief Parsed guard predicate attached to a conditional SMD transition. */
struct GuardExpression
{
    std::string cppExpression; /**< C++ expression over @c owner guard methods. */
    std::vector<std::string> methods; /**< Called left-to-right, including repeated identifiers. */
};

/** @brief Parse the SMD Boolean guard grammar and preserve operand evaluation order. */
[[nodiscard]] GuardExpression parseGuardExpression(std::string_view expression);

/** @brief Parser and structural validator for SMD state-machine definitions. */
class SmdParser
{
public:
    SmdParser() = delete;

    /** @brief parse. */
    [[nodiscard]] static Document parse(std::string_view text);
    /** @brief loadFile. */
    [[nodiscard]] static Document loadFile(const std::string& path);
    /** @brief validate. */
    static void validate(const Document& doc);

    /** @brief Fill deduced events, entry/exit and transition handler names. */
    static void finalize(Document& doc);
};

} // namespace tools::design::statemachine::smd
