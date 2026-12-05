#include "RedrawScheduler.hpp"
#include <algorithm>
#include <hyprland/src/state/workspace/PlacementController.hpp>
#include <hyprland/src/layout/space/Space.hpp>
#include <cmath>
#include <hyprland/src/config/shared/actions/ConfigActions.hpp>
#include <hyprland/src/desktop/view/window/Window.hpp>
#include <hyprland/src/desktop/state/GlobalWindowController.hpp>
#include <hyprland/src/state/WorkspaceState.hpp>
#include <hyprland/src/state/MonitorState.hpp>

#include "Overview.hpp"
#include "Globals.hpp"

// Insert a numbered workspace before an existing workspace.
static PHLWORKSPACE insertWorkspaceBefore(
    Workspace::WorkspaceIDContainer id,
    PHLMONITOR owner
) {
    if (!owner || id == 0)
        return nullptr;

    const auto anchor = findNumberedWorkspace(id);

    if (!anchor || anchor->m_monitor.lock() != owner)
        return nullptr;

    using ID = Workspace::WorkspaceIDContainer;

    std::vector<std::pair<ID, PHLWORKSPACE>> shifted;

    // Find the contiguous range that needs to be shifted.
    ID next = id;

    while (auto ws = findNumberedWorkspace(next)) {
        if (ws->m_monitor.lock() != owner)
            return nullptr;

        shifted.emplace_back(next, ws);

        // Preserve independent monitor ID ranges.
        if (next % 1000 == 0)
            return nullptr;

        ++next;
    }

    // Roll back completed changes if an operation fails.
    std::vector<std::pair<ID, PHLWORKSPACE>> completed;

    auto rollback = [&]() {
        bool success = true;

        for (auto it = completed.rbegin();
             it != completed.rend(); ++it) {

            const auto result =
                Config::Actions::changeWorkspaceID(
                    it->second, it->first
                );

            if (!result)
                success = false;
        }

        return success;
    };

    // Shift existing workspaces from right to left.
    for (auto it = shifted.rbegin();
         it != shifted.rend(); ++it) {

        const auto& [oldID, ws] = *it;

        const auto result =
            Config::Actions::changeWorkspaceID(
                ws, oldID + 1
            );

        if (!result) {
            if (!rollback()) {
                HyprlandAPI::addNotification(
                    pHandle,
                    "Hyprspace: workspace insertion rollback failed",
                    CHyprColor(1, 0.3, 0.2, 1),
                    5000
                );
            }

            return nullptr;
        }

        completed.emplace_back(oldID, ws);
    }

    // Create the new workspace in the freed position.
    auto created = ensureNumberedWorkspace(id, owner);

    if (!created) {
        if (!rollback()) {
            HyprlandAPI::addNotification(
                pHandle,
                "Hyprspace: workspace insertion rollback failed",
                CHyprColor(1, 0.3, 0.2, 1),
                5000
            );
        }

        return nullptr;
    }

    return created;
}

PHLWORKSPACE CHyprspaceWidget::nativeDropWorkspace(
    Vector2D coords
) {
    if (!active)
        return nullptr;

    const auto owner = getOwner();

    if (!owner)
        return nullptr;

    for (const auto& [tile, box] : workspaceBoxes) {
        if (!box.containsPoint(coords))
            continue;

        if (tile.special)
            return nullptr;

        const auto workspace =
            findNumberedWorkspace(tile.numbered);

        if (workspace &&
            workspace->m_monitor.lock() == owner)
            return workspace;

        return nullptr;
    }

    return nullptr;
}

PHLWORKSPACE CHyprspaceWidget::nativeInsertionAnchor(
    Vector2D coords
) {
    if (!active)
        return nullptr;

    const auto owner = getOwner();

    if (!owner)
        return nullptr;

    for (const auto& [id, zone] : insertionBoxes) {
        if (!zone.containsPoint(coords))
            continue;

        const auto anchor = findNumberedWorkspace(id);

        if (anchor &&
            anchor->m_monitor.lock() == owner)
            return anchor;

        return nullptr;
    }

    return nullptr;
}

PHLWORKSPACE CHyprspaceWidget::insertNativeWorkspace(
    PHLWORKSPACE anchor
) {
    if (!active || !anchor)
        return nullptr;

    const auto owner = getOwner();

    if (!owner || anchor->m_monitor.lock() != owner)
        return nullptr;

    for (const auto& [tile, box] : workspaceBoxes) {
        if (tile.special)
            continue;

        if (findNumberedWorkspace(tile.numbered) == anchor)
            return insertWorkspaceBefore(
                tile.numbered, owner
            );
    }

    return nullptr;
}

CHyprspaceWidget::WorkspaceDragDestination
CHyprspaceWidget::workspaceDragDestination(Vector2D coords) {
    WorkspaceDragDestination result{};

    if (!active ||
        !workspaceDragCaptured ||
        !workspaceDragMoved ||
        !workspaceDragSource ||
        !containsScrollPanel(coords))
        return result;

    double width =
        config.workspaceDragIndicatorWidth->value();

    if (!std::isfinite(width))
        width = 4.0;

    width = std::clamp(width, 1.0, 32.0);

    PHLWORKSPACE previous{};
    CBox previousBox{};

    for (const auto& [tile, box] : workspaceDragReferenceBoxes) {
        if (tile.special)
            continue;

        const auto ws = findNumberedWorkspace(tile.numbered);

        if (!ws || ws == workspaceDragSource ||
            box.w <= 0 || box.h <= 0)
            continue;

        if (coords.x < box.x + box.w / 2.0) {
            double x = box.x - width / 2.0;

            if (previous)
                x = (previousBox.x + previousBox.w + box.x)
                    / 2.0 - width / 2.0;

            result.anchor = ws;
            result.after = false;
            result.indicator = {
                x, box.y, width, box.h
            };

            return result;
        }

        previous = ws;
        previousBox = box;
    }

    if (previous) {
        result.anchor = previous;
        result.after = true;
        result.indicator = {
            previousBox.x + previousBox.w - width / 2.0,
            previousBox.y,
            width,
            previousBox.h
        };
    }

    return result;
}

bool CHyprspaceWidget::reorderWorkspace(
    PHLWORKSPACE source,
    PHLWORKSPACE anchor,
    bool after
) {
    const auto owner = getOwner();

    if (!active || !owner || !source || !anchor ||
        source == anchor ||
        source->m_monitor.lock() != owner ||
        anchor->m_monitor.lock() != owner)
        return false;

    using ID = Workspace::WorkspaceIDContainer;

    const auto sourceID = source->numberedID();
    const auto anchorID = anchor->numberedID();

    if (!sourceID || !anchorID ||
        *sourceID < 1 || *anchorID < 1)
        return false;

    const ID base = ((*sourceID - 1) / 1000) * 1000;

    if (((*anchorID - 1) / 1000) * 1000 != base)
        return false;

    std::vector<std::pair<ID, PHLWORKSPACE>> original;

    for (const auto& ref :
         State::workspaceState()->workspaces()) {

        const auto ws = ref.lock();

        if (!ws || ws->m_monitor.lock() != owner)
            continue;

        const auto id = ws->numberedID();

        if (!id || *id <= base || *id > base + 1000)
            continue;

        original.emplace_back(*id, ws);
    }

    std::sort(
        original.begin(), original.end(),
        [](const auto& a, const auto& b) {
            return a.first < b.first;
        }
    );

    std::vector<PHLWORKSPACE> desired;

    bool foundSource = false;

    for (const auto& [id, ws] : original) {
        if (ws == source) {
            foundSource = true;
            continue;
        }

        desired.push_back(ws);
    }

    if (!foundSource)
        return false;

    auto destination = std::find(
        desired.begin(), desired.end(), anchor
    );

    if (destination == desired.end())
        return false;

    if (after)
        ++destination;

    desired.insert(destination, source);

    // Preserve the existing set of numbered IDs.
    bool changed = false;

    for (size_t i = 0; i < original.size(); ++i) {
        if (original[i].second != desired[i]) {
            changed = true;
            break;
        }
    }

    if (!changed)
        return true;

    // Find a globally unused temporary ID inside
    // the same independent monitor range.
    ID temporaryID = 0;

    for (ID candidate = base + 1000;
         candidate > base; --candidate) {

        if (!findNumberedWorkspace(candidate)) {
            temporaryID = candidate;
            break;
        }
    }

    if (temporaryID == 0)
        return false;

    // Record every successful operation for rollback.
    std::vector<std::pair<ID, PHLWORKSPACE>> completed;

    auto changeID = [&](PHLWORKSPACE ws, ID target) {
        const auto previous = ws->numberedID();

        if (!previous)
            return false;

        if (*previous == target)
            return true;

        if (findNumberedWorkspace(target))
            return false;

        const auto result =
            Config::Actions::changeWorkspaceID(ws, target);

        if (!result)
            return false;

        completed.emplace_back(*previous, ws);
        return true;
    };

    auto rollback = [&]() {
        bool success = true;

        for (auto it = completed.rbegin();
             it != completed.rend(); ++it) {

            if (!Config::Actions::changeWorkspaceID(
                    it->second, it->first))
                success = false;
        }

        if (!success) {
            HyprlandAPI::addNotification(
                pHandle,
                "Hyprspace: workspace reorder rollback failed",
                CHyprColor(1, 0.3, 0.2, 1),
                5000
            );
        }

        return false;
    };

    // Free the source ID without destroying its layout.
    if (!changeID(source, temporaryID))
        return false;

    // Resolve the permutation using the available ID.
    ID freeID = *sourceID;

    for (size_t step = 0;
         step <= original.size(); ++step) {

        const auto slot = std::find_if(
            original.begin(), original.end(),
            [&](const auto& entry) {
                return entry.first == freeID;
            }
        );

        if (slot == original.end())
            return rollback();

        const size_t index =
            std::distance(original.begin(), slot);

        const auto next = desired[index];

        if (!next)
            return rollback();

        const auto previous = next->numberedID();

        if (!previous)
            return rollback();

        if (!changeID(next, freeID))
            return rollback();

        if (next == source) {
            // Verify the complete final permutation.
            for (size_t i = 0;
                 i < original.size(); ++i) {

                const auto id =
                    desired[i]->numberedID();

                if (!id || *id != original[i].first)
                    return rollback();
            }

            Hyprspace::RedrawScheduler::request(owner);

            return true;
        }

        freeID = *previous;
    }

    return rollback();
}

bool CHyprspaceWidget::transferWorkspace(
    PHLWORKSPACE source,
    PHLWORKSPACE anchor,
    bool after
) {
    const auto destinationMonitor = getOwner();

    if (!active || !source || !anchor ||
        !destinationMonitor || source == anchor)
        return false;

    const auto sourceMonitor = source->m_monitor.lock();

    if (!sourceMonitor ||
        sourceMonitor == destinationMonitor ||
        anchor->m_monitor.lock() != destinationMonitor)
        return false;

    using ID = Workspace::WorkspaceIDContainer;

    const auto sourceID = source->numberedID();
    const auto anchorID = anchor->numberedID();

    if (!sourceID || !anchorID ||
        *sourceID < 1 || *anchorID < 1)
        return false;

    const ID sourceBase =
        ((*sourceID - 1) / 1000) * 1000;

    const ID destinationBase =
        ((*anchorID - 1) / 1000) * 1000;

    if (sourceBase == destinationBase)
        return false;

    ID highestID = destinationBase;

    // Find the end of the destination monitor range.
    for (const auto& ref :
         State::workspaceState()->workspaces()) {

        const auto ws = ref.lock();

        if (!ws)
            continue;

        const auto id = ws->numberedID();

        if (!id ||
            *id <= destinationBase ||
            *id > destinationBase + 1000)
            continue;

        // Reject ambiguous monitor ownership.
        if (ws->m_monitor.lock() != destinationMonitor)
            return false;

        highestID = std::max(highestID, *id);
    }

    // Reserve one additional slot for local reordering.
    if (highestID >= destinationBase + 999)
        return false;

    const ID incomingID = highestID + 1;

    if (findNumberedWorkspace(incomingID))
        return false;

    const auto& controller =
        State::Workspace::placementController();

    if (!controller)
        return false;

    auto rollback = [&]() {
        bool success = true;

        if (source->m_monitor.lock() != sourceMonitor) {
            controller->moveWorkspaceToMonitor(
                source,
                sourceMonitor,
                true,
                false
            );
        }

        if (source->m_monitor.lock() != sourceMonitor)
            success = false;

        const auto currentID = source->numberedID();

        if (!currentID) {
            success = false;
        } else if (*currentID != *sourceID) {
            if (findNumberedWorkspace(*sourceID) ||
                !Config::Actions::changeWorkspaceID(
                    source, *sourceID))
                success = false;
        }

        if (!success) {
            HyprlandAPI::addNotification(
                pHandle,
                "Hyprspace: workspace transfer rollback failed",
                CHyprColor(1, 0.3, 0.2, 1),
                5000
            );
        }

        Hyprspace::RedrawScheduler::damage(sourceMonitor);
        Hyprspace::RedrawScheduler::damage(destinationMonitor);

        Hyprspace::RedrawScheduler::schedule(sourceMonitor);
        Hyprspace::RedrawScheduler::schedule(destinationMonitor);

        return false;
    };

    // Reserve the destination ID before moving the workspace.
    if (!Config::Actions::changeWorkspaceID(
            source, incomingID))
        return false;

    // Move the actual workspace, not its individual windows.
    // noWarpCursor = true; carryFocus = false.
    controller->moveWorkspaceToMonitor(
        source,
        destinationMonitor,
        true,
        false
    );

    if (source->m_monitor.lock() != destinationMonitor)
        return rollback();

    const auto transferredID = source->numberedID();

    if (!transferredID || *transferredID != incomingID)
        return rollback();

    // Reuse the validated local reorder implementation.
    if (!reorderWorkspace(source, anchor, after))
        return rollback();

    // Recalculate the transferred workspace independently
    // of the active workspace on the destination monitor.
    if (const auto space = source->space()) {
        space->recheckWorkArea();
        space->recalculate();
    }

    // The native placement controller handles replacement
    // of the active workspace on the source monitor.
    // Do not explicitly switch the destination workspace.

    Hyprspace::RedrawScheduler::damage(sourceMonitor);
    Hyprspace::RedrawScheduler::damage(destinationMonitor);

    Hyprspace::RedrawScheduler::schedule(sourceMonitor);
    Hyprspace::RedrawScheduler::schedule(destinationMonitor);

    return true;
}

CHyprspaceWidget::WorkspaceReleaseTransition
    CHyprspaceWidget::workspaceReleaseTransition{};

bool CHyprspaceWidget::beginWorkspaceDrag(Vector2D coords) {
    if (!active || !config.workspaceDragEnabled->value())
        return false;

    if (workspaceDragCaptured ||
        hasPreviewDrag() ||
        hasNativeDrag() ||
        g_layoutManager->dragController()->target())
        return false;

    const auto workspace = nativeDropWorkspace(coords);

    if (!workspace)
        return false;

    bool foundBox = false;

    for (const auto& [tile, box] : workspaceBoxes) {
        if (tile.special ||
            !box.containsPoint(coords) ||
            findNumberedWorkspace(tile.numbered) != workspace ||
            box.w <= 0 || box.h <= 0)
            continue;

        workspaceDragGrabOffset = coords - box.pos();
        workspaceDragSize = box.size();
        foundBox = true;
        break;
    }

    if (!foundBox)
        return false;

    workspaceReleaseTransition = WorkspaceReleaseTransition{};
    workspaceDragSource = workspace;
    workspaceDragPressPosition = coords;
    workspaceDragCaptured = true;
    workspaceDragMoved = false;

    return true;
}

void CHyprspaceWidget::updateWorkspaceDrag(Vector2D coords) {
    if (!workspaceDragCaptured || !workspaceDragSource)
        return;

    if (!config.workspaceDragEnabled->value()) {
        cancelWorkspaceDrag();
        return;
    }

    double threshold = config.workspaceDragThreshold->value();

    if (!std::isfinite(threshold))
        threshold = 6.0;

    threshold = std::clamp(threshold, 1.0, 64.0);

    const auto delta = coords - workspaceDragPressPosition;

    if (delta.x * delta.x + delta.y * delta.y >
        threshold * threshold)
        workspaceDragMoved = true;
}

void CHyprspaceWidget::cancelWorkspaceDrag() {
    workspaceReleaseTransition = WorkspaceReleaseTransition{};
    workspaceDragSource = {};
    workspaceDragMoved = false;
    workspaceDragPressPosition = {};
    workspaceDragGrabOffset = {};
    workspaceDragSize = {};
}

bool CHyprspaceWidget::finishWorkspaceDrag(Vector2D coords) {
    if (!workspaceDragCaptured)
        return false;

    updateWorkspaceDrag(coords);

    WorkspaceReleaseTransition pendingRelease{};

    if (workspaceDragSource && workspaceDragMoved) {
        const auto source = workspaceDragSource;

        const auto monitor =
            State::monitorState()->query().vec(coords).run();

        if (monitor) {
            const auto widget = getWidgetForMonitor(monitor);

            if (widget) {
                const auto destination =
                    widget->workspaceDragDestination(coords);

                if (destination.anchor) {
                    const double configuredScale =
                        config.workspaceDragScale->value();

                    const double scale =
                        std::isfinite(configuredScale)
                            ? std::clamp(configuredScale, 0.25, 2.0)
                            : 1.0;

                    const double configuredOpacity =
                        config.workspaceDragOpacity->value();

                    const double opacity =
                        std::isfinite(configuredOpacity)
                            ? std::clamp(configuredOpacity, 0.0, 1.0)
                            : 0.95;

                    const double duration =
                        config.workspaceLayoutDuration->value();

                    const auto origin = source->m_monitor.lock();

                    const bool changed = origin == monitor
                        ? widget->reorderWorkspace(
                            source,
                            destination.anchor,
                            destination.after
                        )
                        : widget->transferWorkspace(
                            source,
                            destination.anchor,
                            destination.after
                        );

                    if (changed &&
                        widget->isActive() &&
                        config.workspaceLayoutAnimation->value() &&
                        std::isfinite(duration) &&
                        duration > 0.0 &&
                        opacity > 0.0 &&
                        workspaceDragSize.x > 0 &&
                        workspaceDragSize.y > 0) {

                        pendingRelease.workspace = source;
                        pendingRelease.identity =
                            stableWorkspaceIdentity(source);

                        pendingRelease.position =
                            coords - workspaceDragGrabOffset * scale;

                        pendingRelease.size =
                            workspaceDragSize * scale;

                        pendingRelease.opacity = opacity;

                        pendingRelease.duration =
                            std::clamp(duration, 1.0, 2000.0);

                        pendingRelease.started =
                            std::chrono::steady_clock::now();

                        if (origin) {
                            Hyprspace::RedrawScheduler::request(origin);
                        }

                        Hyprspace::RedrawScheduler::request(monitor);
                    }
                }
            }
        }
    }

    cancelWorkspaceDrag();
    workspaceDragCaptured = false;

    workspaceReleaseTransition = pendingRelease;

    return true;
}

bool CHyprspaceWidget::buttonEvent(bool pressed, Vector2D coords) {
    bool Return;

    const auto dragTarget = g_layoutManager->dragController()->target();
    auto targetWindow = dragTarget ? dragTarget->window() : nullptr;

    if (pressed) {
        pressedPreviewWindow = {};
        previewPressPosition = coords;
    }

    // this is for click to exit, we set a timeout for button release
    bool couldExit = false;
    if (pressed)
        lastPressedTime = std::chrono::high_resolution_clock::now();
    else
        if (std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::high_resolution_clock::now() - lastPressedTime).count() < 200)
            couldExit = true;

    std::optional<SOverviewWorkspace> hovered;

    // find which workspace the mouse hovers over
    for (auto& w : workspaceBoxes) {
        const auto& tile = std::get<0>(w);
        const auto& box = std::get<1>(w);
        if (box.containsPoint(coords)) {
            hovered = tile;
            break;
        }
    }

    PHLWORKSPACE targetWorkspace = nullptr;
    if (hovered) {
        if (hovered->special)
            targetWorkspace = ensureDefaultSpecialWorkspace(getOwner());
        else
            targetWorkspace = ensureNumberedWorkspace(hovered->numbered, getOwner());
    }

    // Select a window from its rendered miniature.
    if (pressed && hovered && config.autoDrag->value()) {
        for (auto it = windowBoxes.rbegin();
             it != windowBoxes.rend(); ++it) {
            const auto& [ref, box, clip] = *it;
            if (box.containsPoint(coords) &&
                clip.containsPoint(coords)) {
                if (auto window = ref.lock()) {
                    pressedPreviewWindow = window;
                    previewSize = Vector2D{box.w, box.h};
                    previewGrabOffset = coords - box.pos();
                    return false;
                }
            }
        }
    }

    if (!pressed) {
        auto preview = pressedPreviewWindow.lock();
        pressedPreviewWindow = {};

        const auto delta = coords - previewPressPosition;
        const bool moved =
            delta.x * delta.x + delta.y * delta.y > 36;

        if (preview && moved) {
            if (!preview->mapped())
                return false;

            // Insert a workspace when dropping between previews.
            if (!targetWorkspace) {
                for (const auto& [id, zone] : insertionBoxes) {
                    if (!zone.containsPoint(coords))
                        continue;

                    targetWorkspace =
                        insertWorkspaceBefore(id, getOwner());

                    if (!targetWorkspace)
                        return false;

                    break;
                }
            }

            bool desktopDrop = false;

            if (!targetWorkspace) {
                const auto owner = getOwner();
                if (!owner)
                    return false;

                const double panelHeight =
                    config.panelHeight->value() +
                    config.reservedArea->value();

                const double localY =
                    coords.y - owner->m_position.y;

                const bool outsidePanel =
                    config.onBottom->value()
                    ? localY < owner->m_size.y - panelHeight
                    : localY >= panelHeight;

                if (outsidePanel) {
                    targetWorkspace = owner->m_activeWorkspace;
                    desktopDrop = true;
                }
            }

            if (!targetWorkspace)
                return false;

            if (desktopDrop) {
                if (preview->m_workspace != targetWorkspace)
                    Desktop::globalWindowController()
                        ->moveWindowToWorkspace(preview, targetWorkspace);

                if (preview->isFloating()) {
                    preview->move(
                        coords - preview->backend().reportedSize() / 2.
                    );
                }

                updateLayout();
                Dispatchers::dispatchCloseOverview("all");
                return false;
            }

            if (preview->m_workspace == targetWorkspace) {
                if (!preview->isFloating()) {
                    applyInteractiveDrop(
                        preview, targetWorkspace, coords
                    );
                    updateLayout();
                }

                return false;
            }

            targetWindow = preview;
        }
    }

    // if the cursor is hovering over workspace, clicking should switch workspace instead of starting window drag
    if (config.autoDrag->value() && (targetWorkspace == nullptr || !pressed)) {
        if (g_layoutManager->dragController()->target())
            g_layoutManager->endDragTarget();

        if (pressed) {
            const auto PWINDOW = Desktop::viewState()->hitTest().windowAt(coords, Desktop::View::WINDOW_ONLY, nullptr);
            if (PWINDOW) {
                const auto LT = PWINDOW->layoutTarget();
                if (LT)
                    g_layoutManager->beginDragTarget(LT, MBIND_MOVE);
            }
        }
    }
    Return = false;

    // release window on workspace to drop it in
    if (targetWindow && targetWorkspace != nullptr && !pressed) {
        Desktop::globalWindowController()->moveWindowToWorkspace(targetWindow, targetWorkspace);

        applyInteractiveDrop(
            targetWindow, targetWorkspace, coords
        );

        if (targetWindow->isFloating()) {
            auto targetPos = getOwner()->m_position + (getOwner()->m_size / 2.) - (targetWindow->backend().reportedSize() / 2.);
            targetWindow->move(targetPos);
        }
        if (config.switchOnDrop->value()) {
            if (auto monitor = State::monitorState()->query().id(targetWorkspace->m_monitor->m_id).run())
                monitor->changeWorkspace(targetWorkspace);
            if (config.exitOnSwitch->value() && active) hide();
        }
        updateLayout();
    }
    // click workspace to change to workspace and exit overview
    else if (targetWorkspace && !pressed) {
        auto owner = getOwner();
        if (targetWorkspace->type() == Workspace::eWorkspaceType::SPECIAL) {
            if (owner->m_activeSpecialWorkspace == targetWorkspace)
                owner->setSpecialWorkspace(nullptr);
            else
                owner->setSpecialWorkspace(targetWorkspace);
        }
        else if (auto monitor = State::monitorState()->query().id(targetWorkspace->m_monitor->m_id).run())
            monitor->changeWorkspace(targetWorkspace);
        if (config.exitOnSwitch->value() && active) hide();
    }
        // Click outside workspace previews to close all overviews.
        else if (config.exitOnClick->value() &&
                 targetWorkspace == nullptr &&
                 active &&
                 couldExit &&
                 !pressed) {
            Dispatchers::dispatchCloseOverview("all");
        }

    return Return;
}

static double safeScrollSensitivity(double value) {
    if (!std::isfinite(value))
        return 2.0;

    return std::clamp(value, 0.0, 20.0);
}

bool CHyprspaceWidget::containsScrollPanel(
    Vector2D coords
) {
    const auto owner = getOwner();

    if (!owner || owner->m_scale <= 0)
        return false;

    const auto local =
        (coords - owner->m_position) * owner->m_scale;

    const double height =
        (config.panelHeight->value() +
         config.reservedArea->value()) * owner->m_scale;

    const double y = config.onBottom->value()
        ? owner->m_transformedSize.y - height +
            curYOffset->value()
        : -curYOffset->value();

    const CBox panel = {
        0.0, y,
        owner->m_transformedSize.x,
        height
    };

    return panel.containsPoint(local);
}

void CHyprspaceWidget::scrollBy(
    double delta, bool immediate
) {
    if (!workspaceScrollOffset || !std::isfinite(delta))
        return;

    const double target = std::clamp(
        workspaceScrollOffset->goal() + delta,
        scrollMinimum,
        scrollMaximum
    );

    if (immediate) {
        workspaceScrollOffset->setValueAndWarp(target);
    } else if (workspaceScrollOffset->goal() !=
               static_cast<float>(target)) {
        *workspaceScrollOffset = target;
    }
}

bool CHyprspaceWidget::axisEvent(
    double delta, wl_pointer_axis axis, Vector2D coords
) {
    const auto owner = getOwner();

    if (!owner || !std::isfinite(delta) || delta == 0)
        return false;

    if (containsScrollPanel(coords)) {
        if (axis == WL_POINTER_AXIS_HORIZONTAL_SCROLL) {
            const double direction =
                config.scrollReverse->value() ? 1.0 : -1.0;

            scrollBy(
                delta * direction *
                safeScrollSensitivity(
                    config.scrollSensitivity->value()
                ) * owner->m_scale
            );
        }
    } else if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL) {
        if (auto next = relativeNumberedWorkspace(
                owner, delta < 0 ? -1 : 1))
            owner->changeWorkspace(next);
    }

    return false;
}

bool CHyprspaceWidget::isSwiping() {
    return swiping;
}

bool CHyprspaceWidget::beginSwipe(IPointer::SSwipeBeginEvent e) {
    swiping = true;
    activeBeforeSwipe = active;
    avgSwipeSpeed = 0;
    swipePoints = 0;
    return false;
}

bool CHyprspaceWidget::updateSwipe(IPointer::SSwipeUpdateEvent e) {
    constexpr int fingers = 3;
    const auto distance = HyprConfig::getWorkspaceSwipeDistance().value();

    // restrict swipe to a axis with the most significant movement to prevent misinput
    if (abs(e.delta.x) / abs(e.delta.y) < 1) {
        if (swiping && e.fingers == (uint32_t)fingers) {

            float currentScaling = State::monitorState()->query().vec(g_pInputManager->getMouseCoordsInternal()).run()->m_size.x / distance;

            double scrollDifferential = e.delta.y * (config.reverseSwipe->value() ? -1 : 1) * (config.onBottom->value() ? -1 : 1) * currentScaling;

            curSwipeOffset += scrollDifferential;
            curSwipeOffset = std::clamp<double>(curSwipeOffset, -10, ((config.panelHeight->value() + config.reservedArea->value()) * getOwner()->m_scale));

            avgSwipeSpeed = (avgSwipeSpeed * swipePoints + scrollDifferential) / (swipePoints + 1);

            curYOffset->setValueAndWarp(((config.panelHeight->value() + config.reservedArea->value()) * getOwner()->m_scale) - curSwipeOffset);

            if (curSwipeOffset < 10 && active) hide();
            else if (curSwipeOffset > 10 && !active) show();

            return false;
        }
    }
    else {
        // scroll through panel
        if (e.fingers == (uint32_t)fingers && active) {
            const auto owner = getOwner();

            if (owner && containsScrollPanel(
                    g_pInputManager->getMouseCoordsInternal()
                )) {
                const double direction =
                    config.scrollReverse->value()
                        ? -1.0 : 1.0;

                scrollBy(
                    e.delta.x * direction *
                    safeScrollSensitivity(
                        config.swipeSensitivity->value()
                    ) * owner->m_scale,
                    true
                );

                return false;
            }
        }
    }
    // otherwise, do not cancel the event and perform workspace swipe normally
    return true;
}

// janky asf
bool CHyprspaceWidget::endSwipe(IPointer::SSwipeEndEvent e) {
    swiping = false;
    // force cancel swipe
    if (e.cancelled) {
        if (active) hide();
        curSwipeOffset = -10.;
    }
    else {
        const auto swipeForceSpeed = HyprConfig::getWorkspaceSwipeMinSpeedToForce().value();
        const auto cancelRatio = HyprConfig::getWorkspaceSwipeCancelRatio().value();
        double swipeTravel = (config.panelHeight->value() + config.reservedArea->value()) * getOwner()->m_scale;
        if (activeBeforeSwipe) {
            if ((curSwipeOffset < swipeTravel * cancelRatio) || avgSwipeSpeed < -swipeForceSpeed) {
                if (active) hide();
                else {
                    *curYOffset = (config.panelHeight->value() + config.reservedArea->value()) * getOwner()->m_scale;
                    curSwipeOffset = -10.;
                }
            }
            else {
                // cancel
                if (!active) show();
                else {
                    *curYOffset = 0;
                    curSwipeOffset = (config.panelHeight->value() + config.reservedArea->value()) * getOwner()->m_scale;
                }
            }
        }
        else {
            if ((curSwipeOffset > swipeTravel * (1.f - cancelRatio)) || avgSwipeSpeed > swipeForceSpeed) {
                if (!active) show();
                else {
                    *curYOffset = 0;
                    curSwipeOffset = (config.panelHeight->value() + config.reservedArea->value()) * getOwner()->m_scale;
                }
            }
            else {
                // cancel
                if (active) hide();
                else {
                    *curYOffset = (config.panelHeight->value() + config.reservedArea->value()) * getOwner()->m_scale;
                    curSwipeOffset = -10.;
                }
            }
        }
    }
    avgSwipeSpeed = 0;
    swipePoints = 0;
    return false;
}
