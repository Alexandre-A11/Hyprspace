#pragma once

#include <functional>
#include <tuple>
#include <type_traits>

#include <hyprutils/memory/SharedPtr.hpp>

#include <hyprland/src/plugins/PluginAPI.hpp>
#include <hyprland/src/Compositor.hpp>
#include <hyprland/src/render/Renderer.hpp>
#include <hyprland/src/render/types.hpp>
#include <hyprland/src/managers/input/InputManager.hpp>
#include <hyprland/src/layout/LayoutManager.hpp>
#include <hyprland/src/animation/AnimationManager.hpp>
#include <hyprland/src/config/ConfigValue.hpp>
#include <hyprland/src/config/ConfigManager.hpp>
#include <optional>
#include <hyprland/src/helpers/time/Time.hpp>
#include <hyprland/src/event/EventBus.hpp>
#include <hyprland/src/config/values/types/IntValue.hpp>
#include <hyprland/src/config/values/types/FloatValue.hpp>
#include <hyprland/src/config/values/types/ColorValue.hpp>
#include <hyprland/src/config/values/types/StringValue.hpp>
#include <hyprland/src/state/WorkspaceState.hpp>
#include <hyprland/src/workspace/WorkspaceUtils.hpp>
#include <hyprland/src/render/WindowRenderPresentation.hpp>

// Hyprland v0.54+: cancellable input uses Event::SCallbackInfo (not legacy CEvent*).
using SCallbackInfo = Event::SCallbackInfo;

// Must match Hyprutils::Signal::CSignalT::RefArg (hyprutils/signal/Signal.hpp).
template <typename T>
using HyprSignalRefArg = std::conditional_t<std::is_trivially_copyable_v<T>, T, const T&>;

// Unpack Hyprutils::CSignalT::emit() tuple — first event arg is often stored by value (trivial types).
template <typename EventType, typename Signal>
CHyprSignalListener listenCancellable(Signal& signal, std::function<void(const EventType&, SCallbackInfo&)> handler) {
    struct Hack : Hyprutils::Signal::CSignalBase {
        using CSignalBase::registerListenerInternal;
    };
    return reinterpret_cast<Hack&>(signal).registerListenerInternal([handler](void* args) {
        using Tuple = std::tuple<HyprSignalRefArg<EventType>, HyprSignalRefArg<Event::SCallbackInfo&>>;
        auto* tup = static_cast<Tuple*>(args);
        handler(std::get<0>(*tup), std::get<1>(*tup));
    });
}

inline HANDLE pHandle = NULL;

// IHyprRenderer::renderWindow / renderLayer, 0.57: context and presentation are explicit arguments.
typedef void (*tRenderWindow)(void*, Render::CRenderContext&, PHLWINDOW, PHLMONITOR, const Render::SWindowRenderPresentation&, const Time::steady_tp&, bool, Render::eRenderPassMode, bool, bool);
extern void* pRenderWindow;
typedef void (*tRenderLayer)(void*, Render::CRenderContext&, PHLLS, PHLMONITOR, const Time::steady_tp&, bool, bool, bool);
extern void* pRenderLayer;

inline PHLWORKSPACE findNumberedWorkspace(Workspace::WorkspaceIDContainer id) {
    return State::workspaceState()->query().numbered(Workspace::SWorkspaceNumberedID{id}).run();
}

inline PHLWORKSPACE ensureNumberedWorkspace(Workspace::WorkspaceIDContainer id, PHLMONITOR monitor) {
    if (auto existing = findNumberedWorkspace(id))
        return existing;
    if (!monitor || id < 1)
        return nullptr;
    return State::workspaceState()->createNumbered(Workspace::SWorkspaceNumberedID{id}, monitor);
}

inline PHLWORKSPACE findDefaultSpecialWorkspace() {
    return State::workspaceState()->query().address(Workspace::specialWorkspaceAddressFromName("")).run();
}

inline PHLWORKSPACE ensureDefaultSpecialWorkspace(PHLMONITOR monitor) {
    if (auto existing = findDefaultSpecialWorkspace())
        return existing;
    if (!monitor)
        return nullptr;
    return State::workspaceState()->createSpecial(Workspace::specialWorkspaceAddressFromName(""), monitor);
}

// Navigate existing numbered workspaces without creating new ones.
inline PHLWORKSPACE relativeNumberedWorkspace(PHLMONITOR monitor, int delta) {
    if (!monitor || !monitor->m_activeWorkspace || delta == 0)
        return nullptr;

    const auto current = monitor->m_activeWorkspace->numberedID();

    if (!current)
        return nullptr;

    PHLWORKSPACE candidate = nullptr;

    for (const auto& workspaceRef : State::workspaceState()->workspaces()) {
        const auto workspace = workspaceRef.lock();

        if (!workspace || workspace->m_monitor.lock() != monitor)
            continue;

        const auto id = workspace->numberedID();

        if (!id || *id < 1)
            continue;

        if (delta > 0 && *id > *current) {
            if (!candidate || *id < *candidate->numberedID())
                candidate = workspace;
        } else if (delta < 0 && *id < *current) {
            if (!candidate || *id > *candidate->numberedID())
                candidate = workspace;
        }
    }

    return candidate;
}

struct SConfig {
    SP<Config::Values::CColorValue> panelBaseColor;
    SP<Config::Values::CColorValue> panelBorderColor;
    SP<Config::Values::CColorValue> workspaceActiveBackground;
    SP<Config::Values::CColorValue> workspaceInactiveBackground;
    SP<Config::Values::CColorValue> workspaceActiveBorder;
    SP<Config::Values::CColorValue> workspaceInactiveBorder;

    SP<Config::Values::CIntValue> panelHeight;
    SP<Config::Values::CIntValue> panelBorderWidth;
    SP<Config::Values::CIntValue> workspaceMargin;
    SP<Config::Values::CIntValue> panelPaddingX;
    SP<Config::Values::CIntValue> panelPaddingY;
    SP<Config::Values::CIntValue> workspaceGap;
    SP<Config::Values::CIntValue> workspaceHeight;
    SP<Config::Values::CIntValue> workspaceBorderSize;
    SP<Config::Values::CIntValue> workspaceRounding;
    SP<Config::Values::CIntValue> windowRounding;
    SP<Config::Values::CIntValue> panelRounding;
    SP<Config::Values::CIntValue> workspaceActiveBorderSize;
    SP<Config::Values::CIntValue> workspaceInactiveBorderSize;
    SP<Config::Values::CIntValue> workspaceDragEnabled;
    SP<Config::Values::CFloatValue> workspaceDragThreshold;
    SP<Config::Values::CIntValue> workspaceDragIndicator;
    SP<Config::Values::CFloatValue> workspaceDragIndicatorWidth;
    SP<Config::Values::CFloatValue> workspaceDragScale;
    SP<Config::Values::CFloatValue> workspaceDragOpacity;
    SP<Config::Values::CFloatValue> workspaceDragSourceOpacity;
    SP<Config::Values::CIntValue> workspaceExitAnimation;
    SP<Config::Values::CFloatValue> workspaceExitDuration;
    SP<Config::Values::CIntValue> workspaceEnterAnimation;
    SP<Config::Values::CFloatValue> workspaceEnterDuration;
    SP<Config::Values::CIntValue> workspaceLayoutAnimation;
    SP<Config::Values::CFloatValue> workspaceLayoutDuration;
    SP<Config::Values::CIntValue> workspaceHoverAnimation;
    SP<Config::Values::CFloatValue> workspaceHoverDuration;
    SP<Config::Values::CIntValue> workspaceHoverBorderSize;
    SP<Config::Values::CColorValue> workspaceHoverBorder;
    SP<Config::Values::CColorValue> workspaceHoverBackground;
    SP<Config::Values::CFloatValue> panelOpacity;
    SP<Config::Values::CFloatValue> workspaceWallpaperOpacity;
    SP<Config::Values::CFloatValue> workspaceWindowOpacity;
    SP<Config::Values::CColorValue> workspaceActiveOverlay;
    SP<Config::Values::CColorValue> workspaceInactiveOverlay;
    SP<Config::Values::CColorValue> workspaceHoverOverlay;
    SP<Config::Values::CIntValue> workspaceLabelMode;
    SP<Config::Values::CIntValue> workspaceLabelPosition;
    SP<Config::Values::CIntValue> workspaceLabelFontSize;
    SP<Config::Values::CStringValue> workspaceLabelFontFamily;
    SP<Config::Values::CColorValue> workspaceLabelColor;
    SP<Config::Values::CColorValue> workspaceLabelActiveColor;
    SP<Config::Values::CColorValue> workspaceLabelHoverColor;
    SP<Config::Values::CColorValue> workspaceLabelBackground;
    SP<Config::Values::CIntValue> workspaceLabelPadding;
    SP<Config::Values::CIntValue> workspaceLabelRounding;
    SP<Config::Values::CIntValue> reservedArea;
    SP<Config::Values::CIntValue> adaptiveHeight;
    SP<Config::Values::CIntValue> centerAligned;
    SP<Config::Values::CIntValue> onBottom;
    SP<Config::Values::CIntValue> hideBackgroundLayers;
    SP<Config::Values::CIntValue> hideTopLayers;
    SP<Config::Values::CIntValue> hideOverlayLayers;
    SP<Config::Values::CIntValue> drawActiveWorkspace;
    SP<Config::Values::CIntValue> hideRealLayers;
    SP<Config::Values::CIntValue> affectStrut;
    SP<Config::Values::CIntValue> scaleDesktop;

    SP<Config::Values::CIntValue> overrideGaps;
    SP<Config::Values::CIntValue> gapsIn;
    SP<Config::Values::CIntValue> gapsOut;

    SP<Config::Values::CIntValue> autoDrag;
    SP<Config::Values::CIntValue> openOnDrag;
    SP<Config::Values::CIntValue> autoScroll;
    SP<Config::Values::CFloatValue> autoScrollSpeed;
    SP<Config::Values::CIntValue> autoScrollEdgeSize;
    SP<Config::Values::CIntValue> autoScrollAcceleration;
    SP<Config::Values::CFloatValue> scrollSensitivity;
    SP<Config::Values::CFloatValue> swipeSensitivity;
    SP<Config::Values::CIntValue> scrollReverse;
    SP<Config::Values::CIntValue> exitOnClick;
    SP<Config::Values::CIntValue> switchOnDrop;
    SP<Config::Values::CIntValue> exitOnSwitch;
    SP<Config::Values::CIntValue> showNewWorkspace;
    SP<Config::Values::CIntValue> showEmptyWorkspace;
    SP<Config::Values::CIntValue> showSpecialWorkspace;
    SP<Config::Values::CIntValue> workspacePerWindow;
    SP<Config::Values::CIntValue> workspaceWindowLimit;
    SP<Config::Values::CStringValue> workspaceAppRules;

    SP<Config::Values::CIntValue> disableGestures;
    SP<Config::Values::CIntValue> reverseSwipe;

    SP<Config::Values::CIntValue> disableBlur;
    SP<Config::Values::CFloatValue> overrideAnimSpeed;
    SP<Config::Values::CIntValue> animationFade;
    SP<Config::Values::CIntValue> animationFadeOpen;
    SP<Config::Values::CIntValue> animationFadeClose;
    SP<Config::Values::CFloatValue> animationOpenSpeed;
    SP<Config::Values::CFloatValue> animationCloseSpeed;
    SP<Config::Values::CFloatValue> animationScrollSpeed;
    SP<Config::Values::CFloatValue> animationDragSpeed;
    SP<Config::Values::CStringValue> animationBezier;
    SP<Config::Values::CStringValue> animationOpenBezier;
    SP<Config::Values::CStringValue> animationCloseBezier;
    SP<Config::Values::CStringValue> animationScrollBezier;
    SP<Config::Values::CStringValue> animationDragBezier;
    SP<Config::Values::CFloatValue> dragAlpha;
    SP<Config::Values::CFloatValue> dragPreviewScale;
    SP<Config::Values::CFloatValue> dragPreviewOpacity;
    SP<Config::Values::CFloatValue> dragDestinationOpacity;
    SP<Config::Values::CFloatValue> dragGhostOpacity;
    SP<Config::Values::CIntValue> dragScaleAnimation;
    SP<Config::Values::CIntValue> dragOpacityAnimation;
    SP<Config::Values::CStringValue> exitKey;
};

// Wake idle outputs when a live change moves or resizes thumbnails.
// Otherwise the first frame of the transition waits for unrelated damage.
inline Config::Values::SIntValueOptions layoutRefresh() {
    return {.refresh = Config::Supplementary::REFRESH_LAYOUTS};
}

inline SConfig config = {
    .panelBaseColor = makeShared<Config::Values::CColorValue>("plugin:overview:panelColor", "description", CHyprColor(0, 0, 0, 0).getAsHex()),
    .panelBorderColor = makeShared<Config::Values::CColorValue>("plugin:overview:panelBorderColor", "description", CHyprColor(0, 0, 0, 0).getAsHex()),
    .workspaceActiveBackground = makeShared<Config::Values::CColorValue>("plugin:overview:workspaceActiveBackground", "description", CHyprColor(0, 0, 0, 0.25).getAsHex()),
    .workspaceInactiveBackground = makeShared<Config::Values::CColorValue>("plugin:overview:workspaceInactiveBackground", "description", CHyprColor(0, 0, 0, 0.5).getAsHex()),
    .workspaceActiveBorder = makeShared<Config::Values::CColorValue>("plugin:overview:workspaceActiveBorder", "description", CHyprColor(1, 1, 1, 0.25).getAsHex()),
    .workspaceInactiveBorder = makeShared<Config::Values::CColorValue>("plugin:overview:workspaceInactiveBorder", "description", CHyprColor(1, 1, 1, 0).getAsHex()),

    .panelHeight = makeShared<Config::Values::CIntValue>("plugin:overview:panelHeight", "description", 250, layoutRefresh()),
    .panelBorderWidth = makeShared<Config::Values::CIntValue>("plugin:overview:panelBorderWidth", "description", 2),
    .workspaceMargin = makeShared<Config::Values::CIntValue>("plugin:overview:workspaceMargin", "description", 12, layoutRefresh()),
    .panelPaddingX = makeShared<Config::Values::CIntValue>("plugin:overview:panelPaddingX", "Horizontal panel padding", -1, layoutRefresh()),
    .panelPaddingY = makeShared<Config::Values::CIntValue>("plugin:overview:panelPaddingY", "Vertical panel padding", -1, layoutRefresh()),
    .workspaceGap = makeShared<Config::Values::CIntValue>("plugin:overview:workspaceGap", "Spacing between workspace thumbnails", -1, layoutRefresh()),
    .workspaceHeight = makeShared<Config::Values::CIntValue>("plugin:overview:workspaceHeight", "Independent workspace thumbnail height", -1, layoutRefresh()),
    .workspaceBorderSize = makeShared<Config::Values::CIntValue>("plugin:overview:workspaceBorderSize", "description", 1),
    .workspaceRounding = makeShared<Config::Values::CIntValue>("plugin:overview:workspaceRounding", "Workspace corner radius", 12),
    .windowRounding = makeShared<Config::Values::CIntValue>("plugin:overview:windowRounding", "Window preview corner radius", 6),
    .panelRounding = makeShared<Config::Values::CIntValue>("plugin:overview:panelRounding", "Overview panel corner radius", 0),
    .workspaceActiveBorderSize = makeShared<Config::Values::CIntValue>("plugin:overview:workspaceActiveBorderSize", "Active workspace border width", -1),
    .workspaceInactiveBorderSize = makeShared<Config::Values::CIntValue>("plugin:overview:workspaceInactiveBorderSize", "Inactive workspace border width", -1),
    .workspaceDragEnabled = makeShared<Config::Values::CIntValue>("plugin:overview:workspaceDragEnabled", "Enable workspace dragging", 1),
    .workspaceDragThreshold = makeShared<Config::Values::CFloatValue>("plugin:overview:workspaceDragThreshold", "Workspace drag threshold in logical pixels", 6.0),
    .workspaceDragIndicator = makeShared<Config::Values::CIntValue>("plugin:overview:workspaceDragIndicator", "Show workspace drag destination indicator", 1),
    .workspaceDragIndicatorWidth = makeShared<Config::Values::CFloatValue>("plugin:overview:workspaceDragIndicatorWidth", "Workspace drag indicator width in logical pixels", 4.0),
    .workspaceDragScale = makeShared<Config::Values::CFloatValue>("plugin:overview:workspaceDragScale", "Workspace drag preview scale multiplier", 1.0),
    .workspaceDragOpacity = makeShared<Config::Values::CFloatValue>("plugin:overview:workspaceDragOpacity", "Workspace drag preview opacity", 0.95),
    .workspaceDragSourceOpacity = makeShared<Config::Values::CFloatValue>("plugin:overview:workspaceDragSourceOpacity", "Dragged workspace source opacity", 0.25),
    .workspaceExitAnimation = makeShared<Config::Values::CIntValue>("plugin:overview:workspaceExitAnimation", "Fade out removed workspace tiles", 1),
    .workspaceExitDuration = makeShared<Config::Values::CFloatValue>("plugin:overview:workspaceExitDuration", "Workspace exit duration in milliseconds", 200.0),
    .workspaceEnterAnimation = makeShared<Config::Values::CIntValue>("plugin:overview:workspaceEnterAnimation", "Fade in newly created workspace tiles", 1),
    .workspaceEnterDuration = makeShared<Config::Values::CFloatValue>("plugin:overview:workspaceEnterDuration", "Workspace entry duration in milliseconds", 200.0),
    .workspaceLayoutAnimation = makeShared<Config::Values::CIntValue>("plugin:overview:workspaceLayoutAnimation", "Animate workspace layout changes", 1),
    .workspaceLayoutDuration = makeShared<Config::Values::CFloatValue>("plugin:overview:workspaceLayoutDuration", "Workspace layout transition duration in milliseconds", 200.0),
    .workspaceHoverAnimation = makeShared<Config::Values::CIntValue>("plugin:overview:workspaceHoverAnimation", "Animate workspace hover", 1),
    .workspaceHoverDuration = makeShared<Config::Values::CFloatValue>("plugin:overview:workspaceHoverDuration", "Hover transition duration in milliseconds", 150.0),
    .workspaceHoverBorderSize = makeShared<Config::Values::CIntValue>("plugin:overview:workspaceHoverBorderSize", "Hovered workspace border width", 3),
    .workspaceHoverBorder = makeShared<Config::Values::CColorValue>("plugin:overview:workspaceHoverBorder", "Hovered workspace border color", CHyprColor(1, 1, 1, 1).getAsHex()),
    .workspaceHoverBackground = makeShared<Config::Values::CColorValue>("plugin:overview:workspaceHoverBackground", "Hovered workspace background color", CHyprColor(0, 0, 0, 0).getAsHex()),
    .panelOpacity = makeShared<Config::Values::CFloatValue>("plugin:overview:panelOpacity", "Panel background opacity", 1.0),
    .workspaceWallpaperOpacity = makeShared<Config::Values::CFloatValue>("plugin:overview:workspaceWallpaperOpacity", "Workspace wallpaper opacity", 1.0),
    .workspaceWindowOpacity = makeShared<Config::Values::CFloatValue>("plugin:overview:workspaceWindowOpacity", "Workspace window opacity", 1.0),
    .workspaceActiveOverlay = makeShared<Config::Values::CColorValue>("plugin:overview:workspaceActiveOverlay", "Active workspace overlay", CHyprColor(0, 0, 0, 0).getAsHex()),
    .workspaceInactiveOverlay = makeShared<Config::Values::CColorValue>("plugin:overview:workspaceInactiveOverlay", "Inactive workspace overlay", CHyprColor(0, 0, 0, 0).getAsHex()),
    .workspaceHoverOverlay = makeShared<Config::Values::CColorValue>("plugin:overview:workspaceHoverOverlay", "Hovered workspace overlay", CHyprColor(0, 0, 0, 0).getAsHex()),
    .workspaceLabelMode = makeShared<Config::Values::CIntValue>("plugin:overview:workspaceLabelMode", "workspaceLabelMode", 0, layoutRefresh()),
    .workspaceLabelPosition = makeShared<Config::Values::CIntValue>("plugin:overview:workspaceLabelPosition", "workspaceLabelPosition", 2, layoutRefresh()),
    .workspaceLabelFontSize = makeShared<Config::Values::CIntValue>("plugin:overview:workspaceLabelFontSize", "workspaceLabelFontSize", 14, layoutRefresh()),
    .workspaceLabelFontFamily = makeShared<Config::Values::CStringValue>("plugin:overview:workspaceLabelFontFamily", "workspaceLabelFontFamily", ""),
    .workspaceLabelColor = makeShared<Config::Values::CColorValue>("plugin:overview:workspaceLabelColor", "workspaceLabelColor", CHyprColor(1, 1, 1, 1).getAsHex()),
    .workspaceLabelActiveColor = makeShared<Config::Values::CColorValue>("plugin:overview:workspaceLabelActiveColor", "workspaceLabelActiveColor", CHyprColor(1, 1, 1, 1).getAsHex()),
    .workspaceLabelHoverColor = makeShared<Config::Values::CColorValue>("plugin:overview:workspaceLabelHoverColor", "workspaceLabelHoverColor", CHyprColor(1, 1, 1, 1).getAsHex()),
    .workspaceLabelBackground = makeShared<Config::Values::CColorValue>("plugin:overview:workspaceLabelBackground", "workspaceLabelBackground", CHyprColor(0, 0, 0, 0).getAsHex()),
    .workspaceLabelPadding = makeShared<Config::Values::CIntValue>("plugin:overview:workspaceLabelPadding", "workspaceLabelPadding", 4, layoutRefresh()),
    .workspaceLabelRounding = makeShared<Config::Values::CIntValue>("plugin:overview:workspaceLabelRounding", "workspaceLabelRounding", 6),
    .reservedArea = makeShared<Config::Values::CIntValue>("plugin:overview:reservedArea", "description", 0),
    .adaptiveHeight = makeShared<Config::Values::CIntValue>("plugin:overview:adaptiveHeight", "description", 0), // TODO: implement
    .centerAligned = makeShared<Config::Values::CIntValue>("plugin:overview:centerAligned", "description", 1, layoutRefresh()),
    .onBottom = makeShared<Config::Values::CIntValue>("plugin:overview:onBottom", "description", 0), // TODO: implement
    .hideBackgroundLayers = makeShared<Config::Values::CIntValue>("plugin:overview:hideBackgroundLayers", "description", 0),
    .hideTopLayers = makeShared<Config::Values::CIntValue>("plugin:overview:hideTopLayers", "description", 0),
    .hideOverlayLayers = makeShared<Config::Values::CIntValue>("plugin:overview:hideOverlayLayers", "description", 0),
    .drawActiveWorkspace = makeShared<Config::Values::CIntValue>("plugin:overview:drawActiveWorkspace", "description", 1),
    .hideRealLayers = makeShared<Config::Values::CIntValue>("plugin:overview:hideRealLayers", "description", 1),
    .affectStrut = makeShared<Config::Values::CIntValue>("plugin:overview:affectStrut", "description", 1),
    .scaleDesktop = makeShared<Config::Values::CIntValue>("plugin:overview:scaleDesktop", "Scale desktop proportionally", 0),

    .overrideGaps = makeShared<Config::Values::CIntValue>("plugin:overview:overrideGaps", "description", 1),
    .gapsIn = makeShared<Config::Values::CIntValue>("plugin:overview:gapsIn", "description", 20),
    .gapsOut = makeShared<Config::Values::CIntValue>("plugin:overview:gapsOut", "description", 60),

    .autoDrag = makeShared<Config::Values::CIntValue>("plugin:overview:autoDrag", "description", 1),
    .openOnDrag = makeShared<Config::Values::CIntValue>("plugin:overview:openOnDrag", "Automatically open overview when dragging a window", 0),
    .autoScroll = makeShared<Config::Values::CIntValue>("plugin:overview:autoScroll", "description", 1),
    .autoScrollSpeed = makeShared<Config::Values::CFloatValue>("plugin:overview:autoScrollSpeed", "Automatic scroll speed in logical pixels per second", 600.0),
    .autoScrollEdgeSize = makeShared<Config::Values::CIntValue>("plugin:overview:autoScrollEdgeSize", "Automatic scroll activation zone", 100),
    .autoScrollAcceleration = makeShared<Config::Values::CIntValue>("plugin:overview:autoScrollAcceleration", "Progressive automatic scroll speed", 1),
    .scrollSensitivity = makeShared<Config::Values::CFloatValue>("plugin:overview:scrollSensitivity", "Horizontal scroll sensitivity", 2.0),
    .swipeSensitivity = makeShared<Config::Values::CFloatValue>("plugin:overview:swipeSensitivity", "Horizontal swipe sensitivity", 2.0),
    .scrollReverse = makeShared<Config::Values::CIntValue>("plugin:overview:scrollReverse", "Reverse horizontal scrolling", 0),
    .exitOnClick = makeShared<Config::Values::CIntValue>("plugin:overview:exitOnClick", "description", 1),
    .switchOnDrop = makeShared<Config::Values::CIntValue>("plugin:overview:switchOnDrop", "description", 0),
    .exitOnSwitch = makeShared<Config::Values::CIntValue>("plugin:overview:exitOnSwitch", "description", 0),
    .showNewWorkspace = makeShared<Config::Values::CIntValue>("plugin:overview:showNewWorkspace", "description", 1, layoutRefresh()),
    .showEmptyWorkspace = makeShared<Config::Values::CIntValue>("plugin:overview:showEmptyWorkspace", "description", 1, layoutRefresh()),
    .showSpecialWorkspace = makeShared<Config::Values::CIntValue>("plugin:overview:showSpecialWorkspace", "description", 0, layoutRefresh()),
    .workspacePerWindow = makeShared<Config::Values::CIntValue>("plugin:overview:workspacePerWindow", "Spread new windows across workspaces", 0),
    .workspaceWindowLimit = makeShared<Config::Values::CIntValue>("plugin:overview:workspaceWindowLimit", "Windows a workspace takes before the next one is used", 1),
    .workspaceAppRules = makeShared<Config::Values::CStringValue>("plugin:overview:workspaceAppRules", "Where windows of each app open", ""),

    .disableGestures = makeShared<Config::Values::CIntValue>("plugin:overview:disableGestures", "description", 1),
    .reverseSwipe = makeShared<Config::Values::CIntValue>("plugin:overview:reverseSwipe", "description", 0),

    .disableBlur = makeShared<Config::Values::CIntValue>("plugin:overview:disableBlur", "description", 0),
    .overrideAnimSpeed = makeShared<Config::Values::CFloatValue>("plugin:overview:overrideAnimSpeed", "description", 0.0),
    .animationFade = makeShared<Config::Values::CIntValue>("plugin:overview:animationFade", "Enable overview fade", 1),
    .animationFadeOpen = makeShared<Config::Values::CIntValue>("plugin:overview:animationFadeOpen", "Fade overview when opening", 1),
    .animationFadeClose = makeShared<Config::Values::CIntValue>("plugin:overview:animationFadeClose", "Fade overview when closing", 1),
    .animationOpenSpeed = makeShared<Config::Values::CFloatValue>("plugin:overview:animationOpenSpeed", "Overview opening animation speed", 0.0),
    .animationCloseSpeed = makeShared<Config::Values::CFloatValue>("plugin:overview:animationCloseSpeed", "Overview closing animation speed", 0.0),
    .animationScrollSpeed = makeShared<Config::Values::CFloatValue>("plugin:overview:animationScrollSpeed", "Overview scrolling animation speed", 0.0),
    .animationDragSpeed = makeShared<Config::Values::CFloatValue>("plugin:overview:animationDragSpeed", "Native drag animation speed", 0.0),
    .animationBezier = makeShared<Config::Values::CStringValue>("plugin:overview:animationBezier", "General overview animation curve", ""),
    .animationOpenBezier = makeShared<Config::Values::CStringValue>("plugin:overview:animationOpenBezier", "Overview opening curve", ""),
    .animationCloseBezier = makeShared<Config::Values::CStringValue>("plugin:overview:animationCloseBezier", "Overview closing curve", ""),
    .animationScrollBezier = makeShared<Config::Values::CStringValue>("plugin:overview:animationScrollBezier", "Overview scrolling curve", ""),
    .animationDragBezier = makeShared<Config::Values::CStringValue>("plugin:overview:animationDragBezier", "Native drag animation curve", ""),
    .dragAlpha = makeShared<Config::Values::CFloatValue>("plugin:overview:dragAlpha", "description", 0.2),
    .dragPreviewScale = makeShared<Config::Values::CFloatValue>("plugin:overview:dragPreviewScale", "Drag preview scale multiplier", 1.0),
    .dragPreviewOpacity = makeShared<Config::Values::CFloatValue>("plugin:overview:dragPreviewOpacity", "Cursor drag preview opacity", 0.95),
    .dragDestinationOpacity = makeShared<Config::Values::CFloatValue>("plugin:overview:dragDestinationOpacity", "Predicted destination opacity", 0.50),
    .dragGhostOpacity = makeShared<Config::Values::CFloatValue>("plugin:overview:dragGhostOpacity", "Fallback destination ghost opacity", 0.50),
    .dragScaleAnimation = makeShared<Config::Values::CIntValue>("plugin:overview:dragScaleAnimation", "Animate native drag scale", 1),
    .dragOpacityAnimation = makeShared<Config::Values::CIntValue>("plugin:overview:dragOpacityAnimation", "Animate drag preview opacity", 1),
    .exitKey = makeShared<Config::Values::CStringValue>("plugin:overview:exitKey", "description", "Escape")
};

inline std::string overviewAnimationBezier(
    const std::string& specific,
    const std::string& inherited,
    bool useGeneral = true
) {
    const auto valid = [](const std::string& name) {
        return !name.empty() &&
            Animation::mgr()->bezierExists(name);
    };

    if (valid(specific))
        return specific;

    if (useGeneral) {
        const std::string general =
            config.animationBezier->value();

        if (valid(general))
            return general;
    }

    return inherited;
}

namespace HyprConfig {
    inline std::optional<Config::INTEGER> getIntegerSafe(const std::string& name) {
        auto reply = Config::mgr()->getConfigValue(name);
        if (reply.dataptr && reply.type) {
            if (*reply.type == typeid(Config::INTEGER)) {
                return **reinterpret_cast<Config::INTEGER* const*>(reply.dataptr);
            }
        }
        return std::nullopt;
    }

    inline std::optional<Config::FLOAT> getFloatSafe(const std::string& name) {
        auto reply = Config::mgr()->getConfigValue(name);
        if (reply.dataptr && reply.type) {
            if (*reply.type == typeid(Config::FLOAT)) {
                return **reinterpret_cast<Config::FLOAT* const*>(reply.dataptr);
            }
        }
        return std::nullopt;
    }

    inline std::optional<Config::INTEGER> getWorkspaceSwipeDistance() {
        return getIntegerSafe("gestures:workspace_swipe_distance");
    }
    inline std::optional<Config::INTEGER> getWorkspaceSwipeMinSpeedToForce() {
        return getIntegerSafe("gestures:workspace_swipe_min_speed_to_force");
    }
    inline std::optional<Config::FLOAT> getWorkspaceSwipeCancelRatio() {
        return getFloatSafe("gestures:workspace_swipe_cancel_ratio");
    }
    inline std::optional<Config::INTEGER> getHyprsplitNumWorkspaces() {
        return getIntegerSafe("plugin:hyprsplit:num_workspaces");
    }
    inline std::optional<Config::INTEGER> getSplitMonitorWorkspacesCount() {
        return getIntegerSafe("plugin:split-monitor-workspaces:count");
    }
}

namespace Dispatchers {
    SDispatchResult dispatchToggleOverview(std::string arg);
    SDispatchResult dispatchOpenOverview(std::string arg);
    SDispatchResult dispatchCloseOverview(std::string arg);
}

extern int numWorkspaces;
