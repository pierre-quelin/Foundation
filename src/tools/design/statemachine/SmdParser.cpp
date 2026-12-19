/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "tools/design/statemachine/SmdParser.hpp"

#include "tools/design/statemachine/SmdNaming.hpp"
#include "util/json/Json.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <initializer_list>
#include <sstream>
#include <stdexcept>
#include <unordered_set>

namespace tools::design::statemachine::smd
{

namespace
{

class GuardParser
{
public:
    explicit GuardParser(const std::string_view expression) : _expression{expression}
    {
    }

    [[nodiscard]] GuardExpression parse()
    {
        GuardExpression result;
        result.cppExpression = parseOr(result.methods);
        skipWhitespace();
        if (_position != _expression.size())
        {
            fail("unexpected character");
        }
        return result;
    }

private:
    [[nodiscard]] std::string parseOr(std::vector<std::string>& methods)
    {
        std::string expression = parseAnd(methods);
        while (consume("||"))
        {
            expression = "(" + expression + " || " + parseAnd(methods) + ")";
        }
        return expression;
    }

    [[nodiscard]] std::string parseAnd(std::vector<std::string>& methods)
    {
        std::string expression = parseUnary(methods);
        while (consume("&&"))
        {
            expression = "(" + expression + " && " + parseUnary(methods) + ")";
        }
        return expression;
    }

    [[nodiscard]] std::string parseUnary(std::vector<std::string>& methods)
    {
        if (consume("!"))
        {
            return "(!" + parseUnary(methods) + ")";
        }
        return parsePrimary(methods);
    }

    [[nodiscard]] std::string parsePrimary(std::vector<std::string>& methods)
    {
        if (consume("("))
        {
            std::string expression = parseOr(methods);
            if (!consume(")"))
            {
                fail("expected ')'");
            }
            return "(" + expression + ")";
        }

        skipWhitespace();
        const std::size_t start = _position;
        if (_position == _expression.size() ||
            !(isIdentifierStart(_expression[_position])))
        {
            fail("expected guard name");
        }
        ++_position;
        while (_position < _expression.size() &&
               isIdentifierContinue(_expression[_position]))
        {
            ++_position;
        }

        methods.emplace_back(_expression.substr(start, _position - start));
        return "owner->" + methods.back() + "()";
    }

    [[nodiscard]] bool consume(const std::string_view token)
    {
        skipWhitespace();
        if (_expression.substr(_position, token.size()) != token)
        {
            return false;
        }
        _position += token.size();
        return true;
    }

    void skipWhitespace()
    {
        while (_position < _expression.size() &&
               std::isspace(static_cast<unsigned char>(_expression[_position])) != 0)
        {
            ++_position;
        }
    }

    [[nodiscard]] static bool isIdentifierStart(const char ch)
    {
        const auto value = static_cast<unsigned char>(ch);
        return std::isalpha(value) != 0 || ch == '_';
    }

    [[nodiscard]] static bool isIdentifierContinue(const char ch)
    {
        const auto value = static_cast<unsigned char>(ch);
        return std::isalnum(value) != 0 || ch == '_';
    }

    [[noreturn]] void fail(const std::string_view message) const
    {
        throw std::runtime_error("smd: invalid guard expression '" +
                                 std::string{_expression} + "' at offset " +
                                 std::to_string(_position) + ": " +
                                 std::string{message});
    }

    std::string_view _expression;
    std::size_t _position{0};
};

struct ActionSpec
{
    bool hasHandler{false};
    bool isVirtual{false};
    bool defaultNoOp{false};
    bool armsCheck{false};
    std::vector<std::string> arm;
    std::vector<std::string> cancel;
};

struct ParseContext
{
    std::unordered_map<std::string, std::string> compositeInitialLeaf;
    std::unordered_map<std::string, std::string> localToQualified;
    std::size_t nextGuardGroup{1U};
};

[[nodiscard]] std::string requireString(const util::json::Json& node,
                                        const char* key,
                                        const std::string& path = "smd")
{
    if (!node.is_object() || !node.contains(key) || !node[key].is_string())
    {
        throw std::runtime_error(path + ": missing or invalid '" + key + "'");
    }
    const std::string value = node[key].get<std::string>();
    if (value.empty())
    {
        throw std::runtime_error(path + ": '" + key + "' must not be empty");
    }
    return value;
}

void ensureObjectKeys(const util::json::Json& node,
                      const std::initializer_list<const char*> allowed,
                      const std::string& path)
{
    if (!node.is_object())
    {
        throw std::runtime_error(path + ": expected object");
    }
    for (auto it = node.begin(); it != node.end(); ++it)
    {
        const bool known = std::any_of(allowed.begin(), allowed.end(),
                                       [&](const char* key)
                                       { return it.key() == key; });
        if (!known)
        {
            throw std::runtime_error(path + ": unknown property '" + it.key() + "'");
        }
    }
}

[[nodiscard]] std::string buildQualified(const std::string& parent,
                                        const std::string& local)
{
    return parent.empty() ? local : parent + "_" + local;
}

[[nodiscard]] std::string localNameFromQualified(const std::string& qualified)
{
    const auto pos = qualified.rfind('_');
    return pos == std::string::npos ? qualified : qualified.substr(pos + 1U);
}

[[nodiscard]] std::string parentQualifiedFrom(const std::string& qualified)
{
    const auto pos = qualified.rfind('_');
    return pos == std::string::npos ? std::string{} : qualified.substr(0U, pos);
}

[[nodiscard]] std::string resolveCompositeTarget(
    const std::string& qualified,
    const ParseContext& context)
{
    const auto it = context.compositeInitialLeaf.find(qualified);
    return it == context.compositeInitialLeaf.end() ? qualified : it->second;
}

void registerLocalName(ParseContext& context,
                       const std::string& localName,
                       const std::string& qualified)
{
    const auto [it, inserted] = context.localToQualified.emplace(localName, qualified);
    if (!inserted && it->second != qualified)
    {
        throw std::runtime_error("smd: ambiguous state name '" + localName + "'");
    }
}

void parseStringArray(const util::json::Json& node,
                      std::vector<std::string>& output,
                      const std::string& path)
{
    if (!node.is_array())
    {
        throw std::runtime_error(path + ": expected array of strings");
    }
    for (const auto& value : node)
    {
        if (!value.is_string() || value.get<std::string>().empty())
        {
            throw std::runtime_error(path + ": expected non-empty strings");
        }
        output.push_back(value.get<std::string>());
    }
}

void parseTimerReferences(const util::json::Json& node,
                          std::vector<std::string>& output,
                          const std::string& path)
{
    if (node.is_string())
    {
        if (node.get<std::string>().empty())
        {
            throw std::runtime_error(path + ": timer name must not be empty");
        }
        output.push_back(node.get<std::string>());
        return;
    }
    std::vector<std::string> timers;
    parseStringArray(node, timers, path);
    if (timers.empty())
    {
        throw std::runtime_error(path + ": timer array must not be empty");
    }
    output.insert(output.end(), timers.begin(), timers.end());
}

[[nodiscard]] ActionSpec parseActionSpec(const util::json::Json& row)
{
    ActionSpec spec;
    if (!row.contains("action"))
    {
        return spec;
    }

    const auto& action = row["action"];
    std::vector<util::json::Json> items;
    if (action.is_string() || action.is_object())
    {
        items.push_back(action);
    }
    else if (action.is_array())
    {
        if (action.empty())
        {
            throw std::runtime_error("smd: 'action' array must not be empty");
        }
        for (const auto& item : action)
        {
            items.push_back(item);
        }
    }
    else
    {
        throw std::runtime_error("smd: 'action' expects a string, object, or non-empty array");
    }

    for (const auto& item : items)
    {
        if (item.is_object())
        {
            ensureObjectKeys(item, {"^arm", "^cancel"}, "smd action");
            if (item.size() != 1U)
            {
                throw std::runtime_error("smd: timer action must contain exactly one property");
            }
            if (item.contains("^arm"))
            {
                parseTimerReferences(item["^arm"], spec.arm, "smd action '^arm'");
            }
            else if (item.contains("^cancel"))
            {
                parseTimerReferences(item["^cancel"], spec.cancel, "smd action '^cancel'");
            }
            continue;
        }
        if (!item.is_string() || item.get<std::string>().empty())
        {
            throw std::runtime_error("smd: action items must be non-empty strings or timer objects");
        }

        const std::string value = item.get<std::string>();
        if (value == "^handler")
        {
            spec.hasHandler = true;
        }
        else if (value == "^virtualHandler")
        {
            spec.hasHandler  = true;
            spec.isVirtual   = true;
            spec.defaultNoOp = true;
        }
        else if (value == "^virtual")
        {
            spec.hasHandler  = true;
            spec.isVirtual   = true;
            spec.defaultNoOp = false;
        }
        else if (value == "^check")
        {
            spec.armsCheck = true;
        }
        else if (value.front() == '^')
        {
            throw std::runtime_error("smd: unknown action keyword '" + value + "'");
        }
        else
        {
            spec.hasHandler = true;
        }
    }
    return spec;
}

[[nodiscard]] bool containsState(const Document& doc, const std::string& name)
{
    return std::any_of(doc.states.begin(), doc.states.end(),
                       [&](const State& state) { return state.name == name; });
}

[[nodiscard]] bool containsEvent(const Document& doc, const std::string& name)
{
    return std::find(doc.events.begin(), doc.events.end(), name) != doc.events.end();
}

[[nodiscard]] std::string resolveTarget(const std::string& target,
                                        const std::string& from,
                                        const Document& doc)
{
    if (target.find('.') != std::string::npos)
    {
        std::string normalized = target;
        std::replace(normalized.begin(), normalized.end(), '.', '_');
        const auto composite = doc.compositeInitialLeaf.find(normalized);
        return composite == doc.compositeInitialLeaf.end() ? normalized : composite->second;
    }

    const std::string sibling = buildQualified(parentQualifiedFrom(from), target);
    if (containsState(doc, sibling))
    {
        return sibling;
    }
    if (const auto composite = doc.compositeInitialLeaf.find(sibling);
        composite != doc.compositeInitialLeaf.end())
    {
        return composite->second;
    }
    if (containsState(doc, target))
    {
        return target;
    }
    if (const auto composite = doc.compositeInitialLeaf.find(target);
        composite != doc.compositeInitialLeaf.end())
    {
        return composite->second;
    }

    std::string match;
    for (const auto& state : doc.states)
    {
        if (state.localName == target)
        {
            if (!match.empty())
            {
                throw std::runtime_error("smd: ambiguous transition target '" + target + "'");
            }
            match = state.name;
        }
    }
    if (!match.empty())
    {
        return match;
    }
    for (const auto& composite : doc.composites)
    {
        if (composite.localName == target)
        {
            if (!match.empty())
            {
                throw std::runtime_error("smd: ambiguous transition target '" + target + "'");
            }
            match = doc.compositeInitialLeaf.at(composite.name);
        }
    }
    if (!match.empty())
    {
        return match;
    }
    throw std::runtime_error("smd: unknown transition target '" + target +
                             "' from '" + from + "'");
}

void pushTriggerIfPending(const std::string& from,
                          const std::string& fromLocal,
                          std::string& pendingTrigger,
                          bool& pendingHasAction,
                          Document& doc)
{
    if (pendingTrigger.empty())
    {
        return;
    }
    Transition trigger;
    trigger.kind      = TransitionKind::TriggerCheck;
    trigger.from      = from;
    trigger.fromLocal = fromLocal;
    trigger.on        = pendingTrigger;
    trigger.hasAction = pendingHasAction;
    doc.transitions.push_back(std::move(trigger));
    pendingTrigger.clear();
    pendingHasAction = false;
}

void parseStateEvents(const std::string& from,
                      const std::string& fromLocal,
                      const std::vector<const util::json::Json*>& rows,
                      Document& doc,
                      ParseContext& context)
{
    std::string pendingTrigger;
    bool pendingHasAction = false;

    auto addGuardTransition = [&](const util::json::Json& row,
                                  const std::string& triggerEvent)
    {
        Transition transition;
        transition.kind         = TransitionKind::OnCheck;
        transition.from         = from;
        transition.fromLocal    = fromLocal;
        transition.on           = std::string{CheckEvent};
        transition.triggerEvent = triggerEvent;
        transition.guard        = requireString(row, "guard", "smd guard");
        (void)parseGuardExpression(transition.guard);
        transition.guardGroup = context.nextGuardGroup++;
        transition.to          = requireString(row, "to", "smd guard");
        if (row.contains("else"))
        {
            transition.elseTo = requireString(row, "else", "smd guard");
        }
        const ActionSpec action = parseActionSpec(row);
        transition.hasAction         = action.hasHandler;
        transition.actionVirtual     = action.isVirtual;
        transition.actionDefaultNoOp = action.defaultNoOp;
        doc.transitions.push_back(std::move(transition));
    };

    for (const util::json::Json* rowPtr : rows)
    {
        const auto& row = *rowPtr;
        if (!row.contains("event"))
        {
            ensureObjectKeys(row, {"guard", "to", "else", "action"}, "smd guard");
            const std::string triggerEvent = pendingTrigger;
            pushTriggerIfPending(from, fromLocal, pendingTrigger, pendingHasAction, doc);
            addGuardTransition(row, triggerEvent);
            continue;
        }

        ensureObjectKeys(row, {"event", "guard", "to", "action"}, "smd event");
        const std::string event = requireString(row, "event", "smd event");
        const bool hasGuard     = row.contains("guard");
        const bool hasTo        = row.contains("to");
        const ActionSpec action = parseActionSpec(row);

        if (hasGuard)
        {
            const std::string expression = requireString(row, "guard", "smd event");
            (void)parseGuardExpression(expression);
        }
        if (hasTo)
        {
            (void)requireString(row, "to", "smd event");
        }
        if (hasGuard && !hasTo)
        {
            throw std::runtime_error("smd: event guard requires a target in '" + from +
                                     "' for event '" + event + "'");
        }
        if (hasTo && action.armsCheck)
        {
            throw std::runtime_error("smd: '^check' action cannot be combined with 'to' in state '" +
                                     from + "'");
        }

        if (!hasGuard && !hasTo)
        {
            if (action.armsCheck)
            {
                pendingTrigger    = event;
                pendingHasAction = action.hasHandler;
                continue;
            }
            if (action.hasHandler)
            {
                Transition reaction;
                reaction.kind      = TransitionKind::Internal;
                reaction.from      = from;
                reaction.fromLocal = fromLocal;
                reaction.on        = event;
                reaction.to        = from;
                reaction.hasAction = true;
                doc.transitions.push_back(std::move(reaction));
                continue;
            }
            pendingTrigger    = event;
            pendingHasAction = false;
            continue;
        }

        pushTriggerIfPending(from, fromLocal, pendingTrigger, pendingHasAction, doc);
        Transition transition;
        transition.kind      = TransitionKind::Direct;
        transition.from      = from;
        transition.fromLocal = fromLocal;
        transition.on        = event;
        transition.to        = requireString(row, "to", "smd event");
        transition.hasAction = action.hasHandler;
        if (hasGuard)
        {
            transition.guard = requireString(row, "guard", "smd event");
            (void)parseGuardExpression(transition.guard);
            transition.guardGroup = context.nextGuardGroup++;
        }
        doc.transitions.push_back(std::move(transition));
    }

    if (!pendingTrigger.empty())
    {
        throw std::runtime_error("smd: event '" + pendingTrigger + "' in state '" + from +
                                 "' must be followed by a guard row");
    }
}

void parseStateEvents(const std::string& qualified,
                      const std::string& localName,
                      const util::json::Json& stateNode,
                      State& state,
                      Document& doc,
                      ParseContext& context)
{
    std::vector<const util::json::Json*> events;
    std::vector<const util::json::Json*> guards;

    const auto parseLifecycleAction = [&](const util::json::Json& row,
                                          const bool isEntry)
    {
        ensureObjectKeys(row, {"event", "action"}, "smd lifecycle event");
        const ActionSpec action = parseActionSpec(row);
        const bool hasAction    = row.contains("action");
        if (isEntry)
        {
            state.hasEntry         = action.hasHandler || !hasAction;
            state.entryVirtual     = action.isVirtual;
            state.entryDefaultNoOp = action.defaultNoOp;
            state.entryCheck = action.armsCheck;
            state.arm.insert(state.arm.end(), action.arm.begin(), action.arm.end());
            state.cancel.insert(state.cancel.end(), action.cancel.begin(), action.cancel.end());
        }
        else
        {
            state.hasExit         = action.hasHandler || !hasAction;
            state.exitVirtual     = action.isVirtual;
            state.exitDefaultNoOp = action.defaultNoOp;
            state.cancel.insert(state.cancel.end(), action.cancel.begin(), action.cancel.end());
        }
    };

    if (stateNode.contains("events"))
    {
        if (!stateNode["events"].is_array())
        {
            throw std::runtime_error("smd: state '" + qualified + "' events must be an array");
        }
        for (const auto& row : stateNode["events"])
        {
            if (!row.is_object())
            {
                throw std::runtime_error("smd: events[] expects objects in state '" + qualified + "'");
            }
            const std::string event = requireString(row, "event", "smd event");
            if (event == "^entry")
            {
                parseLifecycleAction(row, true);
            }
            else if (event == "^exit")
            {
                parseLifecycleAction(row, false);
            }
            else
            {
                events.push_back(&row);
            }
        }
    }

    if (stateNode.contains("guards"))
    {
        if (!stateNode["guards"].is_array())
        {
            throw std::runtime_error("smd: state '" + qualified + "' guards must be an array");
        }
        for (const auto& row : stateNode["guards"])
        {
            if (!row.is_object())
            {
                throw std::runtime_error("smd: guards[] expects objects in state '" + qualified + "'");
            }
            guards.push_back(&row);
        }
    }

    events.insert(events.end(), guards.begin(), guards.end());
    if (!events.empty())
    {
        parseStateEvents(qualified, localName, events, doc, context);
    }
}

void parseStateNode(const util::json::Json& stateNode,
                    const std::string& parent,
                    const int depth,
                    const bool initial,
                    Document& doc,
                    ParseContext& context)
{
    ensureObjectKeys(stateNode,
                     {"name", "initial", "depth", "comment", "states", "events", "guards"},
                     "smd state");
    const std::string localName = requireString(stateNode, "name", "smd state");
    const std::string qualified = buildQualified(parent, localName);

    State state;
    state.localName       = localName;
    state.name            = qualified;
    state.parentQualified = parent;
    state.depth           = depth;
    state.initial         = initial;
    if (stateNode.contains("depth"))
    {
        if (!stateNode["depth"].is_number_integer())
        {
            throw std::runtime_error("smd state '" + qualified + "' depth must be an integer");
        }
        state.depth = stateNode["depth"].get<int>();
    }
    if (stateNode.contains("comment"))
    {
        if (!stateNode["comment"].is_string())
        {
            throw std::runtime_error("smd state '" + qualified + "' comment must be a string");
        }
        state.comment = stateNode["comment"].get<std::string>();
    }
    registerLocalName(context, localName, qualified);

    const bool isComposite = stateNode.contains("states");
    if (isComposite)
    {
        if (!stateNode["states"].is_array() || stateNode["states"].empty())
        {
            throw std::runtime_error("smd state '" + qualified + "' states must be a non-empty array");
        }
        const std::string initialChild = requireString(stateNode, "initial", "smd state");
        std::size_t initialCount = 0U;
        for (const auto& child : stateNode["states"])
        {
            if (!child.is_object())
            {
                throw std::runtime_error("smd state '" + qualified + "' child must be an object");
            }
            if (requireString(child, "name", "smd child state") == initialChild)
            {
                ++initialCount;
            }
        }
        if (initialCount != 1U)
        {
            throw std::runtime_error("smd: initial state '" + initialChild +
                                     "' is not a unique direct substate of '" + qualified + "'");
        }
        state.isComposite = true;
        doc.composites.push_back(state);

        const std::string initialChildQualified = buildQualified(qualified, initialChild);
        for (const auto& child : stateNode["states"])
        {
            parseStateNode(child, qualified, depth + 1,
                           requireString(child, "name", "smd child state") == initialChild,
                           doc, context);
        }
        context.compositeInitialLeaf[qualified] =
            resolveCompositeTarget(initialChildQualified, context);
        doc.compositeInitialLeaf[qualified] = context.compositeInitialLeaf[qualified];

        const auto composite = std::find_if(
            doc.composites.begin(), doc.composites.end(),
            [&](const State& value) { return value.name == qualified; });
        if (composite == doc.composites.end())
        {
            throw std::runtime_error("smd: failed to locate composite '" + qualified + "'");
        }
        parseStateEvents(qualified, localName, stateNode, *composite, doc, context);
        return;
    }

    if (stateNode.contains("initial"))
    {
        throw std::runtime_error("smd: leaf state '" + qualified + "' cannot define 'initial'");
    }
    doc.states.push_back(state);
    parseStateEvents(qualified, localName, stateNode, doc.states.back(), doc, context);
}

void parseTimeRequests(const util::json::Json& root, Document& doc)
{
    if (!root.contains("timeRequests"))
    {
        return;
    }
    if (!root["timeRequests"].is_array())
    {
        throw std::runtime_error("smd: 'timeRequests' must be an array");
    }
    std::unordered_set<std::string> names;
    for (const auto& node : root["timeRequests"])
    {
        ensureObjectKeys(node, {"name", "event", "config"}, "smd timeRequest");
        TimeRequestSpec spec;
        spec.name = requireString(node, "name", "smd timeRequest");
        if (!names.insert(spec.name).second)
        {
            throw std::runtime_error("smd: duplicate timeRequest '" + spec.name + "'");
        }
        spec.event = node.contains("event")
                         ? requireString(node, "event", "smd timeRequest")
                         : spec.name;
        spec.configKey = node.contains("config")
                             ? requireString(node, "config", "smd timeRequest")
                             : timeRequestConfigKey(spec.name);
        doc.timeRequests.push_back(std::move(spec));
    }
}

[[nodiscard]] Document parseRoot(const util::json::Json& root)
{
    ensureObjectKeys(root, {"$schema", "machine", "genopt", "initial", "states", "timeRequests"},
                     "smd root");
    Document doc;
    doc.schema  = requireString(root, "$schema");
    if (doc.schema != Schema)
    {
        throw std::runtime_error("smd: unsupported $schema '" + doc.schema +
                                 "' (expected " + std::string{Schema} + ")");
    }
    doc.machine = requireString(root, "machine");
    const std::string initial = requireString(root, "initial");

    if (!root.contains("genopt") || !root["genopt"].is_object())
    {
        throw std::runtime_error("smd: missing or invalid 'genopt'");
    }
    const auto& genopt = root["genopt"];
    ensureObjectKeys(genopt, {"namespace", "generator", "trace", "stateSignal", "virtualHandlers"}, "smd genopt");
    doc.ns = requireString(genopt, "namespace", "smd genopt");
    if (genopt.contains("generator"))
    {
        if (!genopt["generator"].is_string())
        {
            throw std::runtime_error("smd: genopt.generator must be a string");
        }
        doc.generator = genopt["generator"].get<std::string>();
    }
    if (genopt.contains("trace"))
    {
        if (!genopt["trace"].is_boolean())
        {
            throw std::runtime_error("smd: genopt.trace must be a Boolean");
        }
        doc.smTrace = genopt["trace"].get<bool>();
    }
    if (genopt.contains("virtualHandlers"))
    {
        if (!genopt["virtualHandlers"].is_boolean())
        {
            throw std::runtime_error("smd: genopt.virtualHandlers must be a Boolean");
        }
        doc.virtualHandlers = genopt["virtualHandlers"].get<bool>();
    }
    if (genopt.contains("stateSignal"))
    {
        doc.stateSignal = requireString(genopt, "stateSignal", "smd genopt");
    }

    parseTimeRequests(root, doc);
    if (!root.contains("states") || !root["states"].is_array() || root["states"].empty())
    {
        throw std::runtime_error("smd: missing or invalid 'states'");
    }
    std::size_t initialCount = 0U;
    for (const auto& state : root["states"])
    {
        if (!state.is_object())
        {
            throw std::runtime_error("smd: states[] expects objects");
        }
        if (requireString(state, "name", "smd state") == initial)
        {
            ++initialCount;
        }
    }
    if (initialCount != 1U)
    {
        throw std::runtime_error("smd: initial state '" + initial +
                                 "' is not a unique top-level state");
    }

    ParseContext context;
    for (const auto& state : root["states"])
    {
        parseStateNode(state, {}, 1, requireString(state, "name", "smd state") == initial,
                       doc, context);
    }
    doc.initial = resolveCompositeTarget(initial, context);
    return doc;
}

void resolveTransitionTargets(Document& doc)
{
    for (auto& transition : doc.transitions)
    {
        if (transition.kind == TransitionKind::TriggerCheck ||
            transition.kind == TransitionKind::Internal)
        {
            continue;
        }
        transition.to = resolveTarget(transition.to, transition.from, doc);
        if (!transition.elseTo.empty())
        {
            transition.elseTo = resolveTarget(transition.elseTo, transition.from, doc);
        }
    }
}

void expandCompositeBorderTransitions(Document& doc)
{
    const auto isComposite = [&](const std::string& name)
    {
        return std::any_of(doc.composites.begin(), doc.composites.end(),
                           [&](const State& state) { return state.name == name; });
    };
    const auto isDescendant = [](const std::string& state, const std::string& parent)
    {
        std::string current = parentQualifiedFrom(state);
        while (!current.empty())
        {
            if (current == parent)
            {
                return true;
            }
            current = parentQualifiedFrom(current);
        }
        return false;
    };

    std::vector<Transition> expanded;
    expanded.reserve(doc.transitions.size() * 2U);
    for (const auto& transition : doc.transitions)
    {
        if (!isComposite(transition.from))
        {
            expanded.push_back(transition);
            continue;
        }
        bool foundLeaf = false;
        for (const auto& leaf : doc.states)
        {
            if (!isDescendant(leaf.name, transition.from))
            {
                continue;
            }
            foundLeaf = true;
            Transition copy = transition;
            copy.from      = leaf.name;
            copy.fromLocal = leaf.localName;
            expanded.push_back(std::move(copy));
        }
        if (!foundLeaf)
        {
            throw std::runtime_error("smd: composite '" + transition.from +
                                     "' has no leaf states");
        }
    }
    doc.transitions = std::move(expanded);
}

void buildCompositeChains(Document& doc)
{
    doc.compositeChain.clear();
    for (const auto& leaf : doc.states)
    {
        std::vector<std::string> chain;
        std::string parent = leaf.parentQualified;
        while (!parent.empty())
        {
            chain.push_back(parent);
            parent = parentQualifiedFrom(parent);
        }
        std::reverse(chain.begin(), chain.end());
        doc.compositeChain[leaf.name] = std::move(chain);
    }
}

void validateTimeRequests(const Document& doc)
{
    const auto containsTimer = [&](const std::string& name)
    {
        return std::any_of(doc.timeRequests.begin(), doc.timeRequests.end(),
                           [&](const TimeRequestSpec& timer) { return timer.name == name; });
    };
    for (const auto& timer : doc.timeRequests)
    {
        if (!containsEvent(doc, timer.event))
        {
            throw std::runtime_error("smd: timeRequest '" + timer.name +
                                     "' posts unknown event '" + timer.event + "'");
        }
    }
    const auto validateStateTimers = [&](const State& state)
    {
        for (const auto& timer : state.arm)
        {
            if (!containsTimer(timer))
            {
                throw std::runtime_error("smd: state '" + state.name +
                                         "' arms unknown timeRequest '" + timer + "'");
            }
        }
        for (const auto& timer : state.cancel)
        {
            if (!containsTimer(timer))
            {
                throw std::runtime_error("smd: state '" + state.name +
                                         "' cancels unknown timeRequest '" + timer + "'");
            }
        }
    };
    for (const auto& state : doc.states)
    {
        validateStateTimers(state);
    }
    for (const auto& state : doc.composites)
    {
        validateStateTimers(state);
    }
}

} // namespace

GuardExpression parseGuardExpression(const std::string_view expression)
{
    if (expression.empty())
    {
        throw std::runtime_error("smd: guard expression must not be empty");
    }
    return GuardParser{expression}.parse();
}

void SmdParser::finalize(Document& doc)
{
    resolveTransitionTargets(doc);
    expandCompositeBorderTransitions(doc);
    buildCompositeChains(doc);

    std::unordered_set<std::string> events;
    for (const auto& transition : doc.transitions)
    {
        events.insert(transition.on);
        if (transition.kind == TransitionKind::TriggerCheck ||
            transition.kind == TransitionKind::OnCheck)
        {
            events.insert(std::string{CheckEvent});
        }
    }
    for (const auto& timer : doc.timeRequests)
    {
        events.insert(timer.event);
    }
    doc.events.assign(events.begin(), events.end());
    std::sort(doc.events.begin(), doc.events.end());

    for (auto& transition : doc.transitions)
    {
        if (transition.fromLocal.empty())
        {
            transition.fromLocal = localNameFromQualified(transition.from);
        }
        if (transition.hasAction)
        {
            transition.actionHandler =
                transitionHandlerName(transition.fromLocal,
                                      transition.kind == TransitionKind::OnCheck
                                          ? CheckEvent
                                          : transition.on);
        }
    }

    const auto addStateHandlers = [](State& state)
    {
        if (state.hasEntry)
        {
            state.onEntry.push_back(
                HandlerRef{entryHandlerName(state.localName), state.entryVirtual, state.entryDefaultNoOp});
        }
        if (state.hasExit)
        {
            state.onExit.push_back(
                HandlerRef{exitHandlerName(state.localName), state.exitVirtual, state.exitDefaultNoOp});
        }
    };
    for (auto& state : doc.states)
    {
        addStateHandlers(state);
    }
    for (auto& state : doc.composites)
    {
        addStateHandlers(state);
    }
}

Document SmdParser::parse(const std::string_view text)
{
    const util::json::Json root = util::json::Json::parse(text);
    Document doc                = parseRoot(root);
    finalize(doc);
    validate(doc);
    return doc;
}

Document SmdParser::loadFile(const std::string& path)
{
    std::ifstream in(path);
    if (!in)
    {
        throw std::runtime_error("smd: cannot open '" + path + "'");
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return parse(buffer.str());
}

void SmdParser::validate(const Document& doc)
{
    if (doc.schema != Schema)
    {
        throw std::runtime_error("smd: unsupported $schema '" + doc.schema + "'");
    }
    if (doc.machine.empty() || doc.ns.empty())
    {
        throw std::runtime_error("smd: machine and namespace required");
    }
    if (!containsState(doc, doc.initial))
    {
        throw std::runtime_error("smd: initial state '" + doc.initial + "' not in states");
    }

    std::unordered_set<std::string> stateNames;
    for (const auto& state : doc.states)
    {
        if (!stateNames.insert(state.name).second)
        {
            throw std::runtime_error("smd: duplicate state '" + state.name + "'");
        }
    }
    std::unordered_set<std::string> eventNames;
    for (const auto& event : doc.events)
    {
        if (!eventNames.insert(event).second)
        {
            throw std::runtime_error("smd: duplicate event name '" + event + "'");
        }
    }

    for (const auto& transition : doc.transitions)
    {
        if (stateNames.count(transition.from) == 0U)
        {
            throw std::runtime_error("smd: transition from unknown state '" +
                                     transition.from + "'");
        }
        if (eventNames.count(transition.on) == 0U)
        {
            throw std::runtime_error("smd: transition event '" + transition.on +
                                     "' not declared");
        }
        if (!transition.guard.empty())
        {
            (void)parseGuardExpression(transition.guard);
        }
        if (transition.kind != TransitionKind::TriggerCheck &&
            stateNames.count(transition.to) == 0U)
        {
            throw std::runtime_error("smd: transition to unknown state '" +
                                     transition.to + "'");
        }
        if (!transition.elseTo.empty() &&
            stateNames.count(transition.elseTo) == 0U)
        {
            throw std::runtime_error("smd: transition else target '" +
                                     transition.elseTo + "' not in states");
        }
        if (!transition.elseTo.empty() && transition.guard.empty())
        {
            throw std::runtime_error("smd: 'else' requires a guard on transition from '" +
                                     transition.from + "'");
        }
        if (!transition.elseTo.empty() && transition.elseTo == transition.to)
        {
            throw std::runtime_error("smd: 'else' target must differ from 'to' on transition from '" +
                                     transition.from + "'");
        }
    }

    validateTimeRequests(doc);
}

} // namespace tools::design::statemachine::smd
