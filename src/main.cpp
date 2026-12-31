#include "Version.hpp"
#include <hyprland/src/ipc/s1/S1.hpp>
#include "RedrawScheduler.hpp"
#include <hyprland/src/desktop/state/GlobalWindowController.hpp>
#include <hyprland/src/plugins/PluginSystem.hpp>
#include <hyprland/src/plugins/PluginAPI.hpp>
#include <hyprland/src/devices/IPointer.hpp>
#include <hyprland/src/devices/IKeyboard.hpp>
#include <hyprland/src/devices/ITouch.hpp>
#include <hyprland/src/debug/log/Logger.hpp>
#include <hyprland/src/managers/SeatManager.hpp>
#include <hyprland/src/desktop/view/window/Window.hpp>
#include <hyprland/src/desktop/view/window/WindowPresentation.hpp>
#include <hyprland/src/state/MonitorState.hpp>
#include <hyprland/src/pointer/PointerController.hpp>
#include <hyprutils/memory/SharedPtr.hpp>
#include <any>
#include <algorithm>
#include <hyprland/src/plugins/HookSystem.hpp>
#include <hyprland/src/render/Context.hpp>
#include <hyprland/src/render/pass/RectPassElement.hpp>
#include <hyprutils/utils/ScopeGuard.hpp>
#include "Overview.hpp"
#include "Globals.hpp"
#include "Lua.hpp"
#include "SurfaceTracker.hpp"
#include "WindowPlacement.hpp"

void* pRenderWindow;
void* pRenderLayer;

std::vector<std::shared_ptr<CHyprspaceWidget>> g_overviewWidgets;

int numWorkspaces = -1; //hyprsplit/split-monitor-workspaces support

// Event listener handles (auto-unregister when destroyed)
CHyprSignalListener g_pRenderHook;
CHyprSignalListener g_pConfigReloadHook;
CHyprSignalListener g_pOpenLayerHook;
CHyprSignalListener g_pCloseLayerHook;
CHyprSignalListener g_pMouseButtonHook;
CHyprSignalListener g_pDragMotionHook;
CHyprSignalListener g_pDragEndedHook;

static PHLWINDOWREF g_nativeDragWindow{};
static PHLWORKSPACE g_nativeDropWorkspace{};
static PHLWORKSPACE g_nativeInsertionAnchor{};

bool CHyprspaceWidget::hasNativeDrag() {
    return static_cast<bool>(g_nativeDragWindow.lock());
}

PHLWINDOW CHyprspaceWidget::nativeDragWindow() {
    return g_nativeDragWindow.lock();
}

CHyprSignalListener g_pMouseAxisHook;
CHyprSignalListener g_pTouchDownHook;
CHyprSignalListener g_pTouchMoveHook;
CHyprSignalListener g_pTouchUpHook;
CHyprSignalListener g_pSwipeBeginHook;
CHyprSignalListener g_pSwipeUpdateHook;
CHyprSignalListener g_pSwipeEndHook;
CHyprSignalListener g_pKeyPressHook;
CHyprSignalListener g_pSwitchWorkspaceHook;
CHyprSignalListener g_pAddMonitorHook;
CHyprSignalListener g_pStartHook;

APICALL EXPORT std::string PLUGIN_API_VERSION() {
    return HYPRLAND_API_VERSION;
}

std::shared_ptr<CHyprspaceWidget> getWidgetForMonitor(PHLMONITORREF pMonitor) {
    for (auto& widget : g_overviewWidgets) {
        if (!widget) continue;
        if (!widget->getOwner()) continue;
        if (widget->getOwner() == pMonitor) {
            return widget;
        }
    }
    return nullptr;
}

// used to enforce the layout
void refreshWidgets() {
    for (auto& widget : g_overviewWidgets) {
        if (widget != nullptr)
            if (widget->isActive())
                widget->show();
    }
}

bool g_layoutNeedsRefresh = true;

static std::vector<CHyprSignalListener>
    g_structuralRedrawHooks;

static void requestStructuralRedraw() {
    for (const auto& widget : g_overviewWidgets) {
        if (!widget || !widget->isActive())
            continue;

        const auto monitor = widget->getOwner();

        if (!monitor || !monitor->m_enabled ||
            !monitor->m_output)
            continue;

        Hyprspace::RedrawScheduler::request(monitor);
    }
}

static void registerStructuralRedrawHooks() {
    auto& events = Event::bus()->m_events;

    auto redraw = []() {
        requestStructuralRedraw();
    };

    g_structuralRedrawHooks.emplace_back(
        events.window.openLate.listen(redraw));
    g_structuralRedrawHooks.emplace_back(
        events.window.close.listen(redraw));
    g_structuralRedrawHooks.emplace_back(
        events.window.destroy.listen(redraw));
    g_structuralRedrawHooks.emplace_back(
        events.window.moveToWorkspace.listen(redraw));
    g_structuralRedrawHooks.emplace_back(
        events.window.updateState.listen(redraw));
    g_structuralRedrawHooks.emplace_back(
        events.window.floating.listen(redraw));
    g_structuralRedrawHooks.emplace_back(
        events.window.fullscreen.listen(redraw));
    g_structuralRedrawHooks.emplace_back(
        events.window.minimize.listen(redraw));
    g_structuralRedrawHooks.emplace_back(
        events.window.pin.listen(redraw));
    g_structuralRedrawHooks.emplace_back(
        events.workspace.createdLate.listen(redraw));
    g_structuralRedrawHooks.emplace_back(
        events.workspace.removed.listen(redraw));
    g_structuralRedrawHooks.emplace_back(
        events.workspace.renamed.listen(redraw));
    g_structuralRedrawHooks.emplace_back(
        events.workspace.moveToMonitor.listen(redraw));
    g_structuralRedrawHooks.emplace_back(
        events.workspace.active.listen(redraw));
    g_structuralRedrawHooks.emplace_back(
        events.workspace.specialActive.listen(redraw));
    g_structuralRedrawHooks.emplace_back(
        events.layer.opened.listen(redraw));
    g_structuralRedrawHooks.emplace_back(
        events.layer.closed.listen(redraw));
    g_structuralRedrawHooks.emplace_back(
        events.monitor.layoutChanged.listen(redraw));
}


// for restroing dragged window's alpha value
float g_oAlpha = -1;

static CFunctionHook* g_workspaceRenderHook = nullptr;
static bool g_deferOverview = false;

using TRenderWorkspace = void (*)(
    Render::IHyprRenderer*,
    Render::CRenderContext&,
    PHLMONITOR,
    PHLWORKSPACE,
    const Time::steady_tp&,
    const CBox&
);

void onRender(const Event::SRenderStageEvent& event);

static void renderWorkspaceHook(
    Render::IHyprRenderer* renderer,
    Render::CRenderContext& ctx,
    PHLMONITOR monitor,
    PHLWORKSPACE workspace,
    const Time::steady_tp& now,
    const CBox& geometry
) {
    auto original = reinterpret_cast<TRenderWorkspace>(
        g_workspaceRenderHook->m_original
    );

    const auto widget = getWidgetForMonitor(monitor);

    if (!config.scaleDesktop->value() ||
        config.affectStrut->value() ||
        !monitor || !workspace || !widget ||
        g_deferOverview ||
        (!widget->isActive() &&
         !widget->curYOffset->isBeingAnimated())) {
        original(renderer, ctx, monitor, workspace, now, geometry);
        return;
    }

    const double width = monitor->m_transformedSize.x;
    const double height = monitor->m_transformedSize.y;

    const double panelHeight =
        (config.panelHeight->value() +
         config.reservedArea->value()) * monitor->m_scale;

    const double visibleHeight = std::clamp(
        panelHeight - static_cast<double>(widget->curYOffset->value()),
        0.0,
        height * 0.9
    );

    if (visibleHeight < 1.0) {
        original(renderer, ctx, monitor, workspace, now, geometry);
        return;
    }

    const double scale = (height - visibleHeight) / height;
    const double scaledWidth = width * scale;
    const double scaledHeight = height * scale;

    const double x = (width - scaledWidth) / 2.0;
    const double y = config.onBottom->value() ? 0.0 : visibleHeight;

    // Hyprland applies translation before scaling.
    const CBox scaledGeometry = {
        x / scale,
        y / scale,
        scaledWidth,
        scaledHeight
    };

    auto& pass = Render::IHyprRenderer::currentPass(ctx);

    CRectPassElement::SRectData background;
    background.box = {0, 0, width, height};
    background.color = config.panelBaseColor->value();
    pass.add(makeUnique<CRectPassElement>(background));

    {
        g_deferOverview = true;
        Hyprutils::Utils::CScopeGuard reset([] {
            g_deferOverview = false;
        });

        original(
            renderer, ctx, monitor, workspace,
            now, scaledGeometry
        );
    }

    // Draw after the original renderer resets its transform.
    onRender({
        RENDER_POST_WINDOWS,
        monitor,
        std::ref(ctx)
    });
}

static void installWorkspaceRenderHook() {
    const auto matches =
        HyprlandAPI::findFunctionsByName(pHandle, "renderWorkspace");

    void* address = nullptr;

    for (const auto& match : matches) {
        if (match.demangled.contains("IHyprRenderer::renderWorkspace(") &&
            match.demangled.contains("CBox const&")) {
            if (address && address != match.address)
                return;
            address = match.address;
        }
    }

    if (!address)
        return;

    g_workspaceRenderHook = HyprlandAPI::createFunctionHook(
        pHandle,
        address,
        reinterpret_cast<const void*>(&renderWorkspaceHook)
    );

    if (g_workspaceRenderHook && !g_workspaceRenderHook->hook()) {
        HyprlandAPI::removeFunctionHook(pHandle, g_workspaceRenderHook);
        g_workspaceRenderHook = nullptr;
    }

    if (!g_workspaceRenderHook) {
        HyprlandAPI::addNotification(
            pHandle,
            "Hyprspace: desktop scaling hook unavailable",
            CHyprColor(1, 0.4, 0.2, 1),
            5000
        );
    }
}

void onRender(const Event::SRenderStageEvent& event) {
    const auto renderStage = event.stage;

    // refresh layout after scheduled recalculation on monitors were carried out in renderMonitor
    if (renderStage == eRenderStage::RENDER_PRE) {
        if (g_layoutNeedsRefresh) {
            refreshWidgets();
            g_layoutNeedsRefresh = false;
        }
    }
    else if (renderStage == eRenderStage::RENDER_PRE_WINDOWS) {


        const auto widget = getWidgetForMonitor(event.monitor);
        if (widget != nullptr)
            if (widget->getOwner()) {
                //widget->draw();
                const auto dragTarget = g_layoutManager->dragController()->target();
                const auto curWindow = dragTarget ? dragTarget->window() : nullptr;
                if (curWindow) {
                    if (widget->isActive()) {
                        g_oAlpha = curWindow->presentation().alpha(Desktop::View::WINDOW_ALPHA_ACTIVE)->goal();
                        curWindow->presentation().alpha(Desktop::View::WINDOW_ALPHA_ACTIVE)->setValueAndWarp(0); // HACK: hide dragged window for the actual pass
                    }
                }
                else g_oAlpha = -1;
            }
            else g_oAlpha = -1;
        else g_oAlpha = -1;

    }
    else if (renderStage == eRenderStage::RENDER_POST_WINDOWS) {
        if (g_deferOverview)
            return;

        const auto widget = getWidgetForMonitor(event.monitor);

        if (widget != nullptr)
            if (widget->getOwner()) {
                if (!event.context)
                    return;
                auto& ctx = event.context->get();
                widget->draw(ctx);
                if (g_oAlpha != -1) {
                    const auto dragTarget = g_layoutManager->dragController()->target();
                    const auto curWindow = dragTarget ? dragTarget->window() : nullptr;
                    if (curWindow) {
                        curWindow->presentation().alpha(Desktop::View::WINDOW_ALPHA_ACTIVE)->setValueAndWarp(config.dragAlpha->value());
                        curWindow->m_ruleApplicator->noBlur().unset(Desktop::Types::PRIORITY_SET_PROP);
                        const auto time = Time::steadyNow();
                        const auto cursor =
                            g_pInputManager->getMouseCoordsInternal();

                        const auto cursorMonitor =
                            State::monitorState()->query().vec(cursor).run();

                        const auto cursorWidget =
                            getWidgetForMonitor(cursorMonitor);

                        const bool overPreview =
                            CHyprspaceWidget::hasNativeDrag() &&
                            cursorWidget &&
                            cursorWidget->containsNativeDragPanel(cursor);

                        const float targetScale = overPreview
                            ? cursorWidget->nativeDragTargetScale()
                            : 1.F;

                        const bool scaledDrag =
                            CHyprspaceWidget::hasNativeDrag() &&
                            cursorWidget &&
                            CHyprspaceWidget::updateNativeDragAnimation(
                                targetScale
                            );

                        if (scaledDrag) {
                            if (widget == cursorWidget) {
                                if (!widget->drawScaledNativeDrag(
                                        ctx, curWindow
                                    )) {
                                    (*(tRenderWindow)pRenderWindow)(
                                        g_pHyprRenderer.get(),
                                        ctx,
                                        curWindow,
                                        widget->getOwner(),
                                        curWindow->presentation()
                                            .renderPresentation(),
                                        time,
                                        true,
                                        Render::RENDER_PASS_MAIN,
                                        false,
                                        false
                                    );
                                }
                            }
                        } else {
                            (*(tRenderWindow)pRenderWindow)(
                                g_pHyprRenderer.get(),
                                ctx,
                                curWindow,
                                widget->getOwner(),
                                curWindow->presentation()
                                    .renderPresentation(),
                                time,
                                true,
                                Render::RENDER_PASS_MAIN,
                                false,
                                false
                            );
                        }
                        curWindow->m_ruleApplicator->noBlur().unset(Desktop::Types::PRIORITY_SET_PROP);
                        curWindow->presentation().alpha(Desktop::View::WINDOW_ALPHA_ACTIVE)->setValueAndWarp(g_oAlpha);
                    }
                }
                g_oAlpha = -1;
            }

    }
}

// event hook, currently this is only here to re-hide top layer panels on workspace change
void onWorkspaceChange(PHLWORKSPACE pWorkspace) {

    if (!pWorkspace) return;

    auto widget = getWidgetForMonitor(State::monitorState()->query().id(pWorkspace->m_monitor->m_id).run());
    if (widget != nullptr)
        if (widget->isActive())
            widget->show();
}


static decltype(
    Event::bus()->m_events.input.mouse.move.listen(
        [](Vector2D, Event::SCallbackInfo&) {}
    )
) g_pMouseHoverHook;

void onDragMotion() {
    if (!config.openOnDrag->value())
        return;

    const auto& controller = g_layoutManager->dragController();

    if (!controller || controller->mode() != MBIND_MOVE)
        return;

    const auto target = controller->target();

    if (!target || !target->window())
        return;

    if (controller->exclusiveDeviceGrab())
        return;

    g_nativeDragWindow = target->window();

    Dispatchers::dispatchOpenOverview("all");
}

void onNativeDragEnded() {
    CHyprspaceWidget::resetNativeDragAnimation();
    const auto window = g_nativeDragWindow.lock();
    auto workspace = g_nativeDropWorkspace;
    const auto anchor = g_nativeInsertionAnchor;

    g_nativeDragWindow = {};
    g_nativeDropWorkspace = {};
    g_nativeInsertionAnchor = {};

    if (!window)
        return;

    if (!window->mapped()) {
        Dispatchers::dispatchCloseOverview("all");
        return;
    }

    // Create the workspace only after native drag ends.
    if (!workspace && anchor) {
        const auto monitor = anchor->m_monitor.lock();

        if (monitor) {
            const auto widget = getWidgetForMonitor(monitor);

            if (widget && widget->isActive())
                workspace = widget->insertNativeWorkspace(anchor);
        }
    }

    if (!workspace) {
        Dispatchers::dispatchCloseOverview("all");
        return;
    }

    const auto owner = workspace->m_monitor.lock();

    if (!owner) {
        Dispatchers::dispatchCloseOverview("all");
        return;
    }

    if (window->m_workspace != workspace) {
        Desktop::globalWindowController()
            ->moveWindowToWorkspace(window, workspace);

        if (window->isFloating()) {
            window->move(
                owner->m_position +
                owner->m_size / 2. -
                window->backend().reportedSize() / 2.
            );
        }
    }

    if (auto widget = getWidgetForMonitor(owner)) {
        widget->applyInteractiveDrop(
            window,
            workspace,
            g_pInputManager->getMouseCoordsInternal()
        );
    }

    g_layoutNeedsRefresh = true;
}

// event hook for click and drag interaction
void onMouseButton(const IPointer::SButtonEvent& event, SCallbackInfo& info) {
    const SP<IPointer> pointer = g_pSeatManager->m_mouse.lock();
    if (!pointer)
        return;

    if (event.button == BTN_RIGHT) {
        const auto coords =
            g_pInputManager->getMouseCoordsInternal();

        const bool pressed =
            event.state == WL_POINTER_BUTTON_STATE_PRESSED;

        if (!pressed) {
            if (CHyprspaceWidget::finishWorkspaceDrag(coords))
                info.cancelled = true;

            return;
        }

        const auto monitor =
            State::monitorState()->query().vec(coords).run();

        const auto widget = getWidgetForMonitor(monitor);

        if (widget && widget->beginWorkspaceDrag(coords))
            info.cancelled = true;

        return;
    }

    if (event.button != BTN_LEFT) return;

    if (CHyprspaceWidget::hasWorkspaceDragCapture()) {
        info.cancelled = true;
        return;
    }

    const auto pressed = event.state == WL_POINTER_BUTTON_STATE_PRESSED;

    if (!pressed &&
        g_nativeDragWindow.lock() &&
        g_layoutManager->dragController()->target() &&
        g_layoutManager->dragController()->mode() == MBIND_MOVE &&
        !CHyprspaceWidget::hasPreviewDrag()) {

        g_nativeDropWorkspace = {};
        g_nativeInsertionAnchor = {};

        const auto coords =
            g_pInputManager->getMouseCoordsInternal();

        const auto monitor =
            State::monitorState()->query().vec(coords).run();

        const auto widget = getWidgetForMonitor(monitor);

        if (widget && widget->isActive()) {
            g_nativeDropWorkspace =
                widget->nativeDropWorkspace(coords);

            if (!g_nativeDropWorkspace)
                g_nativeInsertionAnchor =
                    widget->nativeInsertionAnchor(coords);
        }

        return;
    }

    const auto pMonitor = State::monitorState()->query().vec(g_pInputManager->getMouseCoordsInternal()).run();
    if (pMonitor) {
        const auto widget = getWidgetForMonitor(pMonitor);
        if (widget) {
            if (widget->isActive()) {
                info.cancelled = !widget->buttonEvent(pressed, g_pInputManager->getMouseCoordsInternal());
                return;
            }
        }
    }


    if (!pressed && CHyprspaceWidget::hasPreviewDrag()) {
        CHyprspaceWidget::cancelPreviewDrag();
        info.cancelled = true;
    }
}

// event hook for scrolling through panel and workspaces
void onMouseAxis(const IPointer::SAxisEvent& event, SCallbackInfo& info) {

    const auto pMonitor = State::monitorState()->query().vec(g_pInputManager->getMouseCoordsInternal()).run();
    if (pMonitor) {
        const auto widget = getWidgetForMonitor(pMonitor);
        if (widget) {
            if (widget->isActive()) {
                info.cancelled = !widget->axisEvent(event.delta, event.axis, g_pInputManager->getMouseCoordsInternal());
            }
        }
    }

}

// event hook for swipe
void onSwipeBegin(const IPointer::SSwipeBeginEvent& event, SCallbackInfo& info) {

    if (config.disableGestures->value()) return;

    const auto widget = getWidgetForMonitor(State::monitorState()->query().vec(g_pInputManager->getMouseCoordsInternal()).run());
    if (widget != nullptr)
        widget->beginSwipe(event);

    // end other widget swipe
    for (auto& w : g_overviewWidgets) {
        if (w != widget && w->isSwiping()) {
            IPointer::SSwipeEndEvent dummy;
            dummy.cancelled = true;
            w->endSwipe(dummy);
        }
    }
}

// event hook for update swipe, most of the swiping mechanics are here
void onSwipeUpdate(const IPointer::SSwipeUpdateEvent& event, SCallbackInfo& info) {

    if (config.disableGestures->value()) return;

    const auto widget = getWidgetForMonitor(State::monitorState()->query().vec(g_pInputManager->getMouseCoordsInternal()).run());
    if (widget != nullptr)
        info.cancelled = !widget->updateSwipe(event);
}

// event hook for end swipe
void onSwipeEnd(const IPointer::SSwipeEndEvent& event, SCallbackInfo& info) {

    if (config.disableGestures->value()) return;

    const auto widget = getWidgetForMonitor(State::monitorState()->query().vec(g_pInputManager->getMouseCoordsInternal()).run());
    if (widget != nullptr)
        widget->endSwipe(event);
}

// Close overview with configurable key
void onKeyPress(const IKeyboard::SKeyEvent& event, SCallbackInfo& info) {
    const SP<IKeyboard> keyboard = g_pSeatManager->m_keyboard.lock();
    if (!keyboard || !keyboard->m_xkbSymState)
        return;

    const auto keycode = event.keycode + 8;
    const xkb_keysym_t keysym = xkb_state_key_get_one_sym(keyboard->m_xkbSymState, keycode);

    const std::string cfgExitKey = config.exitKey->value();
    if (cfgExitKey.empty())
        return;

    const xkb_keysym_t cfgExitKeysym = xkb_keysym_from_name(cfgExitKey.c_str(), XKB_KEYSYM_CASE_INSENSITIVE);

    if (keysym == cfgExitKeysym) {

        // Handle native drag cancellation
        if (g_nativeDragWindow.lock()) {
            g_nativeDropWorkspace = {};
            g_nativeInsertionAnchor = {};
            Dispatchers::dispatchCloseOverview("all");
            return;
        }

        // close all panels
        bool overviewActive = false;
        for (auto& widget : g_overviewWidgets) {
            if (widget != nullptr && widget->isActive()) {
                widget->hide();
                overviewActive = true;
            }
        }

        // Only cancel event if overview was active and closed
        if (overviewActive)
            info.cancelled = true;
    }
}

PHLMONITOR g_pTouchedMonitor;

void onTouchDown(const ITouch::SDownEvent& event, SCallbackInfo& info) {
    if (!event.device)
        return;

    auto targetMonitor = State::monitorState()->query().name(!event.device->m_boundOutput.empty() ? event.device->m_boundOutput : "").run();
    targetMonitor = targetMonitor ? targetMonitor : State::monitorState()->query().vec(g_pInputManager->getMouseCoordsInternal()).run();

    const auto widget = getWidgetForMonitor(targetMonitor);
    if (widget != nullptr && targetMonitor != nullptr) {
        if (widget->isActive()) {
            Vector2D pos = targetMonitor->m_position + event.pos * targetMonitor->m_size;
            info.cancelled = !widget->buttonEvent(true, pos);
            if (info.cancelled) {
                g_pTouchedMonitor = targetMonitor;
                Pointer::pointerController()->warpTo(pos);
                g_pInputManager->refocus();
            }
        }
    }
}

void onTouchMove(const ITouch::SMotionEvent& event, SCallbackInfo& info) {
    if (g_pTouchedMonitor == nullptr) return;

    Pointer::pointerController()->warpTo(g_pTouchedMonitor->m_position + g_pTouchedMonitor->m_size * event.pos);
    g_pInputManager->simulateMouseMovement();
}

void onTouchUp(const ITouch::SUpEvent& event, SCallbackInfo& info) {
    const auto widget = getWidgetForMonitor(g_pTouchedMonitor);
    if (widget != nullptr && g_pTouchedMonitor != nullptr)
        if (widget->isActive())
            info.cancelled = !widget->buttonEvent(false, g_pInputManager->getMouseCoordsInternal());

    g_pTouchedMonitor = nullptr;
}

SDispatchResult Dispatchers::dispatchToggleOverview(std::string arg) {
    auto currentMonitor = State::monitorState()->query().vec(g_pInputManager->getMouseCoordsInternal()).run();
    auto widget = getWidgetForMonitor(currentMonitor);
    if (widget) {
        if (arg.contains("all")) {
            if (widget->isActive()) {
                for (auto& widget : g_overviewWidgets) {
                    if (widget != nullptr)
                        if (widget->isActive())
                            widget->hide();
                }
            }
            else {
                for (auto& widget : g_overviewWidgets) {
                    if (widget != nullptr)
                        if (!widget->isActive())
                            widget->show();
                }
            }
        }
        else
            widget->isActive() ? widget->hide() : widget->show();
    }
    return SDispatchResult{};
}

SDispatchResult Dispatchers::dispatchOpenOverview(std::string arg) {
    if (arg.contains("all")) {
        for (auto& widget : g_overviewWidgets) {
            if (!widget->isActive()) widget->show();
        }
    }
    else {
        auto currentMonitor = State::monitorState()->query().vec(g_pInputManager->getMouseCoordsInternal()).run();
        auto widget = getWidgetForMonitor(currentMonitor);
        if (widget)
            if (!widget->isActive()) widget->show();
    }
    return SDispatchResult{};
}

SDispatchResult Dispatchers::dispatchCloseOverview(std::string arg) {
    if (arg.contains("all")) {
        for (auto& widget : g_overviewWidgets) {
            if (widget->isActive()) widget->hide();
        }
    }
    else {
        auto currentMonitor = State::monitorState()->query().vec(g_pInputManager->getMouseCoordsInternal()).run();
        auto widget = getWidgetForMonitor(currentMonitor);
        if (widget)
            if (widget->isActive()) widget->hide();
    }
    return SDispatchResult{};
}

void* findFunctionBySymbol(HANDLE inHandle, const std::string func, const std::string sym) {
    // should return all functions
    auto funcSearch = HyprlandAPI::findFunctionsByName(inHandle, func);
    for (auto f : funcSearch) {
        if (f.demangled.contains(sym))
            return f.address;
    }
    return nullptr;
}

void reloadConfig() {
    CHyprspaceWidget::updateNativeDragConfig();

    for (auto& widget : g_overviewWidgets) {
        widget->updateConfig();
        if (widget->isActive() || widget->isSwiping()) {
            widget->hide();
            IPointer::SSwipeEndEvent dummy;
            dummy.cancelled = true;
            widget->endSwipe(dummy);
        }
    }

    // get number of workspaces from hyprsplit or split-monitor-workspaces plugin config
    numWorkspaces = -1;
    auto numWorkspacesOpt = HyprConfig::getHyprsplitNumWorkspaces();
    if (!numWorkspacesOpt.has_value())
        numWorkspacesOpt = HyprConfig::getSplitMonitorWorkspacesCount();
    if (numWorkspacesOpt.has_value())
        numWorkspaces = numWorkspacesOpt.value();

    // TODO: schedule frame for monitor?
}

void registerMonitors() {
    // create a widget for each monitor
    for (auto& m : State::monitorState()->monitors()) {
        if (getWidgetForMonitor(m) != nullptr) continue;
        CHyprspaceWidget* widget = new CHyprspaceWidget(m->m_id);
        g_overviewWidgets.emplace_back(widget);
    }
}

APICALL EXPORT PLUGIN_DESCRIPTION_INFO PLUGIN_INIT(HANDLE inHandle) {
    pHandle = inHandle;

    Log::logger->log(Log::DEBUG, "Loading overview plugin");

    HyprlandAPI::addConfigValueV2(pHandle, config.panelBaseColor);
    HyprlandAPI::addConfigValueV2(pHandle, config.panelBorderColor);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceActiveBackground);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceInactiveBackground);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceActiveBorder);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceInactiveBorder);

    HyprlandAPI::addConfigValueV2(pHandle, config.panelHeight);
    HyprlandAPI::addConfigValueV2(pHandle, config.panelBorderWidth);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceMargin);
    HyprlandAPI::addConfigValueV2(pHandle, config.panelPaddingX);
    HyprlandAPI::addConfigValueV2(pHandle, config.panelPaddingY);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceGap);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceHeight);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceBorderSize);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceRounding);
    HyprlandAPI::addConfigValueV2(pHandle, config.windowRounding);
    HyprlandAPI::addConfigValueV2(pHandle, config.panelRounding);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceActiveBorderSize);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceInactiveBorderSize);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceDragEnabled);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceDragThreshold);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceDragIndicator);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceDragIndicatorWidth);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceDragScale);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceDragOpacity);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceDragSourceOpacity);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceExitAnimation);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceExitDuration);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceEnterAnimation);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceEnterDuration);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceLayoutAnimation);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceLayoutDuration);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceHoverAnimation);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceHoverDuration);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceHoverBorderSize);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceHoverBorder);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceHoverBackground);
    HyprlandAPI::addConfigValueV2(pHandle, config.panelOpacity);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceWallpaperOpacity);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceWindowOpacity);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceActiveOverlay);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceInactiveOverlay);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceHoverOverlay);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceLabelMode);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceLabelPosition);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceLabelFontSize);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceLabelFontFamily);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceLabelColor);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceLabelActiveColor);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceLabelHoverColor);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceLabelBackground);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceLabelPadding);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceLabelRounding);
    HyprlandAPI::addConfigValueV2(pHandle, config.reservedArea);
    HyprlandAPI::addConfigValueV2(pHandle, config.adaptiveHeight);
    HyprlandAPI::addConfigValueV2(pHandle, config.centerAligned);
    HyprlandAPI::addConfigValueV2(pHandle, config.onBottom);
    HyprlandAPI::addConfigValueV2(pHandle, config.hideBackgroundLayers);
    HyprlandAPI::addConfigValueV2(pHandle, config.hideTopLayers);
    HyprlandAPI::addConfigValueV2(pHandle, config.hideOverlayLayers);
    HyprlandAPI::addConfigValueV2(pHandle, config.drawActiveWorkspace);
    HyprlandAPI::addConfigValueV2(pHandle, config.hideRealLayers);
    HyprlandAPI::addConfigValueV2(pHandle, config.affectStrut);
    HyprlandAPI::addConfigValueV2(pHandle, config.scaleDesktop);

    HyprlandAPI::addConfigValueV2(pHandle, config.overrideGaps);
    HyprlandAPI::addConfigValueV2(pHandle, config.gapsIn);
    HyprlandAPI::addConfigValueV2(pHandle, config.gapsOut);

    HyprlandAPI::addConfigValueV2(pHandle, config.autoDrag);
    HyprlandAPI::addConfigValueV2(pHandle, config.openOnDrag);
    HyprlandAPI::addConfigValueV2(pHandle, config.autoScroll);
    HyprlandAPI::addConfigValueV2(pHandle, config.autoScrollSpeed);
    HyprlandAPI::addConfigValueV2(pHandle, config.autoScrollEdgeSize);
    HyprlandAPI::addConfigValueV2(pHandle, config.autoScrollAcceleration);
    HyprlandAPI::addConfigValueV2(pHandle, config.scrollSensitivity);
    HyprlandAPI::addConfigValueV2(pHandle, config.swipeSensitivity);
    HyprlandAPI::addConfigValueV2(pHandle, config.scrollReverse);
    HyprlandAPI::addConfigValueV2(pHandle, config.exitOnClick);
    HyprlandAPI::addConfigValueV2(pHandle, config.switchOnDrop);
    HyprlandAPI::addConfigValueV2(pHandle, config.exitOnSwitch);
    HyprlandAPI::addConfigValueV2(pHandle, config.showNewWorkspace);
    HyprlandAPI::addConfigValueV2(pHandle, config.showEmptyWorkspace);
    HyprlandAPI::addConfigValueV2(pHandle, config.showSpecialWorkspace);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspacePerWindow);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceWindowLimit);
    HyprlandAPI::addConfigValueV2(pHandle, config.workspaceAppRules);

    HyprlandAPI::addConfigValueV2(pHandle, config.disableGestures);
    HyprlandAPI::addConfigValueV2(pHandle, config.reverseSwipe);

    HyprlandAPI::addConfigValueV2(pHandle, config.disableBlur);
    HyprlandAPI::addConfigValueV2(pHandle, config.overrideAnimSpeed);
    HyprlandAPI::addConfigValueV2(pHandle, config.animationFade);
    HyprlandAPI::addConfigValueV2(pHandle, config.animationFadeOpen);
    HyprlandAPI::addConfigValueV2(pHandle, config.animationFadeClose);
    HyprlandAPI::addConfigValueV2(pHandle, config.animationOpenSpeed);
    HyprlandAPI::addConfigValueV2(pHandle, config.animationCloseSpeed);
    HyprlandAPI::addConfigValueV2(pHandle, config.animationScrollSpeed);
    HyprlandAPI::addConfigValueV2(pHandle, config.animationDragSpeed);
    HyprlandAPI::addConfigValueV2(pHandle, config.animationBezier);
    HyprlandAPI::addConfigValueV2(pHandle, config.animationOpenBezier);
    HyprlandAPI::addConfigValueV2(pHandle, config.animationCloseBezier);
    HyprlandAPI::addConfigValueV2(pHandle, config.animationScrollBezier);
    HyprlandAPI::addConfigValueV2(pHandle, config.animationDragBezier);
    HyprlandAPI::addConfigValueV2(pHandle, config.dragAlpha);
    HyprlandAPI::addConfigValueV2(pHandle, config.dragPreviewScale);
    HyprlandAPI::addConfigValueV2(pHandle, config.dragPreviewOpacity);
    HyprlandAPI::addConfigValueV2(pHandle, config.dragDestinationOpacity);
    HyprlandAPI::addConfigValueV2(pHandle, config.dragGhostOpacity);
    HyprlandAPI::addConfigValueV2(pHandle, config.dragScaleAnimation);
    HyprlandAPI::addConfigValueV2(pHandle, config.dragOpacityAnimation);
    HyprlandAPI::addConfigValueV2(pHandle, config.exitKey);

    g_pConfigReloadHook = Event::bus()->m_events.config.reloaded.listen([]() { reloadConfig(); });
    g_pStartHook = Event::bus()->m_events.start.listen([]() {
        reloadConfig();
        registerMonitors();
    });
    HyprlandAPI::reloadConfig();

    HyprlandAPI::addDispatcherV2(pHandle, "overview:toggle", Dispatchers::dispatchToggleOverview);
    HyprlandAPI::addDispatcherV2(pHandle, "overview:open", Dispatchers::dispatchOpenOverview);
    HyprlandAPI::addDispatcherV2(pHandle, "overview:close", Dispatchers::dispatchCloseOverview);

    registerLuaBindings(pHandle);

    Hyprspace::SurfaceTracker::initialize();
    registerStructuralRedrawHooks();
    Hyprspace::WindowPlacement::initialize();

    const auto statsCommand =
        HyprlandAPI::registerHyprCtlCommand(
            pHandle,
            IPC::Socket1::SCommand{
                .name = "hyprspace stats",
                .match = IPC::Socket1::COMMAND_MATCH_EXACT,
                .handler = [](const IPC::Socket1::SRequest& request) {
                    return IPC::Socket1::SResponse{
                        Hyprspace::SurfaceTracker::statistics(
                            request.format == IPC::Socket1::FORMAT_JSON
                        )
                    };
                }
            }
        );

    if (!statsCommand)
        LOG(Log::ERR,
            "[Hyprspace] Failed to register statistics command");

    g_pRenderHook = Event::bus()->m_events.render.stage.listen([](const Event::SRenderStageEvent& event) { onRender(event); });

    // refresh on layer change
    g_pOpenLayerHook = Event::bus()->m_events.layer.opened.listen([](PHLLS) { g_layoutNeedsRefresh = true; });
    g_pCloseLayerHook = Event::bus()->m_events.layer.closed.listen([](PHLLS) { g_layoutNeedsRefresh = true; });


    g_pMouseButtonHook = listenCancellable<IPointer::SButtonEvent>(Event::bus()->m_events.input.mouse.button, onMouseButton);


    g_pMouseHoverHook =
        Event::bus()->m_events.input.mouse.move.listen(
            [](Vector2D, Event::SCallbackInfo&) {
                CHyprspaceWidget::updateWorkspaceDrag(
                    g_pInputManager->getMouseCoordsInternal()
                );

                for (const auto& monitor :
                     State::monitorState()->monitors()) {

                    if (!monitor || !monitor->m_enabled ||
                        !monitor->m_output)
                        continue;

                    const auto widget =
                        getWidgetForMonitor(monitor);

                    if (!widget || !widget->isActive())
                        continue;

                    Hyprspace::RedrawScheduler::request(monitor);
                }
            });

    g_pDragMotionHook =
        g_layoutManager->dragController()->m_events.motion.listen([]() {
            onDragMotion();
        });

    g_pDragEndedHook =
    g_layoutManager->dragController()->m_events.ended.listen([]() {
        onNativeDragEnded();
    });

    g_pMouseAxisHook = listenCancellable<IPointer::SAxisEvent>(Event::bus()->m_events.input.mouse.axis, onMouseAxis);

    g_pTouchDownHook = listenCancellable<ITouch::SDownEvent>(Event::bus()->m_events.input.touch.down, onTouchDown);
    g_pTouchMoveHook = listenCancellable<ITouch::SMotionEvent>(Event::bus()->m_events.input.touch.motion, onTouchMove);
    g_pTouchUpHook = listenCancellable<ITouch::SUpEvent>(Event::bus()->m_events.input.touch.up, onTouchUp);

    g_pSwipeBeginHook = listenCancellable<IPointer::SSwipeBeginEvent>(Event::bus()->m_events.gesture.swipe.begin, onSwipeBegin);
    g_pSwipeUpdateHook = listenCancellable<IPointer::SSwipeUpdateEvent>(Event::bus()->m_events.gesture.swipe.update, onSwipeUpdate);
    g_pSwipeEndHook = listenCancellable<IPointer::SSwipeEndEvent>(Event::bus()->m_events.gesture.swipe.end, onSwipeEnd);

    g_pKeyPressHook = listenCancellable<IKeyboard::SKeyEvent>(Event::bus()->m_events.input.keyboard.key, onKeyPress);

    g_pSwitchWorkspaceHook = Event::bus()->m_events.workspace.active.listen(onWorkspaceChange);

    pRenderWindow = findFunctionBySymbol(pHandle, "renderWindow", "IHyprRenderer::renderWindow");
    if (!pRenderWindow)
        pRenderWindow = findFunctionBySymbol(pHandle, "renderWindow", "CHyprRenderer::renderWindow");
    pRenderLayer = findFunctionBySymbol(pHandle, "renderLayer", "IHyprRenderer::renderLayer");
    if (!pRenderLayer)
        pRenderLayer = findFunctionBySymbol(pHandle, "renderLayer", "CHyprRenderer::renderLayer");

    registerMonitors();
    g_pAddMonitorHook = Event::bus()->m_events.monitor.added.listen([](PHLMONITOR) { registerMonitors(); });

    installWorkspaceRenderHook();

    CHyprspaceWidget::initNativeDragAnimation();

    return {"Hyprspace", "Workspace overview", "KZdkm", Hyprspace::VERSION};
}

APICALL EXPORT void PLUGIN_EXIT() {
    g_structuralRedrawHooks.clear();
    Hyprspace::WindowPlacement::shutdown();
    Hyprspace::SurfaceTracker::shutdown();

    if (g_workspaceRenderHook) {
        HyprlandAPI::removeFunctionHook(pHandle, g_workspaceRenderHook);
        g_workspaceRenderHook = nullptr;
    }
    g_deferOverview = false;

    g_pRenderHook.reset();
    g_pConfigReloadHook.reset();
    g_pOpenLayerHook.reset();
    g_pCloseLayerHook.reset();
    g_pMouseButtonHook.reset();
    g_pMouseHoverHook.reset();
    g_pDragMotionHook.reset();
    g_pDragEndedHook.reset();

    g_nativeDragWindow = {};
    g_nativeDropWorkspace = {};
    g_nativeInsertionAnchor = {};
    g_pMouseAxisHook.reset();
    g_pTouchDownHook.reset();
    g_pTouchMoveHook.reset();
    g_pTouchUpHook.reset();
    g_pSwipeBeginHook.reset();
    g_pSwipeUpdateHook.reset();
    g_pSwipeEndHook.reset();
    g_pKeyPressHook.reset();
    g_pSwitchWorkspaceHook.reset();
    g_pAddMonitorHook.reset();
    g_pStartHook.reset();

    CHyprspaceWidget::destroyNativeDragAnimation();
    CHyprspaceWidget::clearWorkspaceLabelCache();

    g_overviewWidgets.clear();

    pRenderWindow = nullptr;
    pRenderLayer = nullptr;
    pHandle = nullptr;
}
