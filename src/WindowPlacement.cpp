#include "WindowPlacement.hpp"

#include "AppRules.hpp"
#include "Globals.hpp"

#include <hyprland/src/config/shared/actions/ConfigActions.hpp>
#include <hyprland/src/config/shared/workspace/WorkspaceRuleManager.hpp>
#include <hyprland/src/debug/log/Logger.hpp>
#include <hyprland/src/desktop/rule/windowRule/WindowRuleApplicator.hpp>
#include <hyprland/src/desktop/state/WindowState.hpp>
#include <hyprland/src/desktop/view/Group.hpp>
#include <hyprland/src/desktop/view/window/Window.hpp>
#include <hyprland/src/desktop/view/window/WindowGroupMembership.hpp>
#include <hyprland/src/desktop/view/window/WindowMetadata.hpp>
#include <hyprland/src/managers/fullscreen/FullscreenController.hpp>

namespace Hyprspace::WindowPlacement {

static std::vector<CHyprSignalListener> g_hooks;

// Windows that opened without a class. Some applications set it a moment later.
static std::vector<PHLWINDOWREF> g_unnamed;

// The last window that began to open over a fullscreen one. Hyprland may end that
// fullscreen before the new window can be placed.
static PHLWINDOWREF g_overFullscreen;

static bool fullscreen(const PHLWINDOW& window) {
    return window && Fullscreen::controller()->getFullscreenModes(window).internal == Fullscreen::FSMODE_FULLSCREEN;
}

static std::string appOf(const PHLWINDOW& window) {
    const auto& initial = window->metadata().initialAppID();
    return initial.empty() ? window->metadata().appID() : initial;
}

static bool pinned(const PHLWINDOW& window) {
    return (window->m_state & Desktop::View::WINDOW_STATE_PINNED) != Desktop::View::WINDOW_STATE_NONE;
}

// Dialogs and helper windows belong with the window that opened them.
static bool belongsToAnother(const PHLWINDOW& window) {
    const auto traits = window->backend().traits();
    return window->backend().parent() || traits.modal || traits.transient || traits.overrideRedirect || appOf(window).starts_with("xdg-desktop-portal");
}

// Empty, or with fewer than `limit` windows. Apps that asked for a workspace of their
// own or for a group, and fullscreen windows such as games, do not share by the limit.
static bool hasRoom(const PHLWORKSPACE& workspace, const PHLWINDOW& except, int64_t limit, const std::vector<AppRules::Rule>& rules) {
    bool    empty = true;
    int64_t count = 0;

    for (const auto& other : Desktop::windowState()->windows()) {
        if (!other || other == except || !other->mapped() || other->m_workspace != workspace || pinned(other))
            continue;

        empty = false;

        if (limit <= 1)
            break;

        if (belongsToAnother(other))
            continue;

        const auto rule = AppRules::find(rules, appOf(other));

        if ((rule && rule->placement != AppRules::Placement::Here) || fullscreen(other))
            return false;

        ++count;
    }

    return empty || (limit > 1 && count < limit);
}

// The current workspace if it has room, or the next one of the same monitor that does.
static PHLWORKSPACE nextWorkspace(const PHLWINDOW& window, const PHLMONITOR& monitor, int64_t limit, const std::vector<AppRules::Rule>& rules) {
    const auto current = window->m_workspace;

    if (hasRoom(current, window, g_overFullscreen.lock() == window ? 1 : limit, rules))
        return current;

    const auto size = numWorkspaces > 0 ? numWorkspaces : 1000;
    const auto id   = AppRules::nextFree(current->numberedID().value_or(0), size, [&](int64_t candidate) {
        if (const auto existing = findNumberedWorkspace(candidate))
            return existing->m_monitor.lock() == monitor && hasRoom(existing, window, limit, rules);

        const auto bound = Config::workspaceRuleMgr()->getBoundMonitorForWS(std::to_string(candidate));
        return !bound || bound == monitor;
    });

    return id ? ensureNumberedWorkspace(id, monitor) : nullptr;
}

// Where another app of the group already is, preferring the same monitor.
static PHLWORKSPACE groupWorkspace(const PHLWINDOW& window, const PHLMONITOR& monitor, const std::vector<AppRules::Rule>& rules, const std::string& group) {
    PHLWORKSPACE found;

    for (const auto& other : Desktop::windowState()->windows()) {
        if (!other || other == window || !other->mapped() || !other->m_workspace || other->onSpecialWorkspace() || pinned(other) || belongsToAnother(other))
            continue;

        const auto rule = AppRules::find(rules, appOf(other));

        if (!rule || rule->placement != AppRules::Placement::Group || !AppRules::same(rule->group, group))
            continue;

        if (other->m_workspace->m_monitor.lock() == monitor)
            return other->m_workspace;

        found = other->m_workspace;
    }

    return found;
}

static void place(const PHLWINDOW& window, bool named) {
    if (!window || !window->mapped() || !window->m_workspace)
        return;

    const auto rules     = AppRules::parse(config.workspaceAppRules->value()).rules;
    const auto rule      = AppRules::find(rules, appOf(window));
    const bool perWindow = config.workspacePerWindow->value();

    if (rule ? rule->placement == AppRules::Placement::Here : !perWindow || named)
        return;

    const auto monitor = window->m_workspace->m_monitor.lock();
    const auto group   = window->grouping().group();

    // The user's own workspace rules, special workspaces and window groups come first.
    if (!monitor || window->onSpecialWorkspace() || pinned(window) || !window->m_ruleApplicator->static_.workspace.empty() || (group && group->size() > 1) ||
        belongsToAnother(window) || (!rule && window->backend().traits().suggestsFloat))
        return;

    PHLWORKSPACE target;

    if (rule && rule->placement == AppRules::Placement::Group)
        target = groupWorkspace(window, monitor, rules, rule->group);

    if (!target)
        target = nextWorkspace(window, monitor, rule ? 1 : config.workspaceWindowLimit->value(), rules);

    if (!target || target == window->m_workspace)
        return;

    // A window that opened out of sight, or asked not to be focused, stays out of the way.
    const bool silent = window->m_workspace != monitor->m_activeWorkspace || (window->m_state & Desktop::View::WINDOW_STATE_NO_INITIAL_FOCUS) != Desktop::View::WINDOW_STATE_NONE;

    if (const auto moved = Config::Actions::moveToWorkspace(target, silent, window); !moved)
        LOG(Log::ERR, "[Hyprspace] Could not place a new window: {}", moved.error().message);
}

void initialize() {
    auto& events = Event::bus()->m_events.window;

    g_hooks.push_back(events.openEarly.listen([](PHLWINDOW window) {
        const auto workspace = window ? window->m_workspace : nullptr;
        const auto covered   = workspace ? Fullscreen::controller()->getFullscreenWindow(workspace) : nullptr;
        g_overFullscreen     = covered != window && fullscreen(covered) ? PHLWINDOWREF(window) : PHLWINDOWREF();
    }));
    g_hooks.push_back(events.openLate.listen([](PHLWINDOW window) {
        if (window && appOf(window).empty())
            g_unnamed.emplace_back(window);
        place(window, false);
    }));
    g_hooks.push_back(events.class_.listen([](PHLWINDOW window) {
        // Only a rule for this app is news; the general option already acted.
        if (std::erase_if(g_unnamed, [&](const PHLWINDOWREF& ref) { return ref.expired() || ref.lock() == window; }) && !appOf(window).empty())
            place(window, true);
    }));
    g_hooks.push_back(events.destroy.listen([](PHLWINDOWREF) { std::erase_if(g_unnamed, [](const PHLWINDOWREF& ref) { return ref.expired(); }); }));
}

void shutdown() {
    g_hooks.clear();
    g_unnamed.clear();
    g_overFullscreen.reset();
}

} // namespace Hyprspace::WindowPlacement
