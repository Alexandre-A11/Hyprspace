#include "RedrawScheduler.hpp"
#include "Overview.hpp"
#include "Globals.hpp"
#include <cmath>
#include <hyprland/src/config/shared/animation/AnimationTree.hpp>
#include <hyprland/src/managers/fullscreen/FullscreenController.hpp>
#include <hyprland/src/state/WorkspaceState.hpp>
#include <hyprland/src/state/MonitorState.hpp>

static double overviewAnimationSpeed(
    double specific, double inherited
) {
    if (std::isfinite(specific) && specific > 0)
        return specific;

    const double general = config.overrideAnimSpeed->value();

    if (std::isfinite(general) && general > 0)
        return general;

    return inherited;
}

void CHyprspaceWidget::updatePanelAnimationSpeed(
    bool opening
) {
    const auto inherited =
        Config::animationTree()
            ->getAnimationPropertyConfig("windows")
            ->pValues.lock();

    if (!inherited || !curAnimationConfig)
        return;

    curAnimationConfig->internalSpeed =
        overviewAnimationSpeed(
            opening
                ? config.animationOpenSpeed->value()
                : config.animationCloseSpeed->value(),
            inherited->internalSpeed
        );

    curAnimationConfig->internalBezier =
        overviewAnimationBezier(
            opening
                ? config.animationOpenBezier->value()
                : config.animationCloseBezier->value(),
            inherited->internalBezier
        );
}

CHyprspaceWidget::CHyprspaceWidget(uint64_t inOwnerID) {
    ownerID = inOwnerID;

    const auto inheritedAnimation =
        Config::animationTree()
            ->getAnimationPropertyConfig("windows")
            ->pValues.lock();

    curAnimationConfig =
        makeShared<Hyprutils::Animation::SAnimationPropertyConfig>(
            *inheritedAnimation
        );

    curAnimationConfig->pValues = curAnimationConfig;

    updatePanelAnimationSpeed(true);

    scrollAnimationConfig =
        makeShared<Hyprutils::Animation::SAnimationPropertyConfig>(
            *inheritedAnimation
        );

    scrollAnimationConfig->pValues = scrollAnimationConfig;

    scrollAnimationConfig->internalSpeed =
        overviewAnimationSpeed(
            config.animationScrollSpeed->value(),
            inheritedAnimation->internalSpeed
        );

    scrollAnimationConfig->internalBezier =
        overviewAnimationBezier(
            config.animationScrollBezier->value(),
            inheritedAnimation->internalBezier
        );

    Animation::mgr()->createAnimation(
        0.F, curYOffset,
        curAnimationConfig, AVARDAMAGE_ENTIRE
    );

    Animation::mgr()->createAnimation(
        0.F, workspaceScrollOffset,
        scrollAnimationConfig, AVARDAMAGE_ENTIRE
    );
    curYOffset->setValueAndWarp(config.panelHeight->value());
    workspaceScrollOffset->setValueAndWarp(0);
}

// TODO: implement deconstructor and delete widget on monitor unplug
CHyprspaceWidget::~CHyprspaceWidget() {}

PHLMONITOR CHyprspaceWidget::getOwner() {
    return State::monitorState()->query().id(ownerID).run();
}

void CHyprspaceWidget::show() {
    auto owner = getOwner();
    if (!owner) return;

    if (prevFullscreen.empty()) {
        // unfullscreen all windows
        for (auto& w_ws : State::workspaceState()->workspaces()) {
            const auto ws = w_ws.lock();
            if (ws && ws->m_monitor && ws->m_monitor->m_id == ownerID) {
                const auto w = Fullscreen::controller()->getFullscreenWindow(ws);
                if (w != nullptr && Fullscreen::controller()->getFullscreenModes(w).internal != Fullscreen::FSMODE_NONE) {
                    // Drop only the compositor's internal mode. FULLSCREEN_MUTATION_TRANSFER
                    // leaves the client's own fullscreen state alone, so youtube can restore.
                    prevFullscreen.emplace_back(std::make_tuple(PHLWINDOWREF(w), Fullscreen::controller()->getFullscreenModes(w).internal));
                    Fullscreen::controller()->setFullscreenMode(w, Fullscreen::FSMODE_NONE, std::nullopt, std::nullopt, Fullscreen::FULLSCREEN_MUTATION_TRANSFER);
                }
            }
        }
    }

    // hide top and overlay layers
    // FIXME: ensure input is disabled for hidden layers
    if (oLayerAlpha.empty() && config.hideRealLayers->value()) {
        for (auto& ls : owner->m_layerSurfaceLayers[2]) {
            //ls->startAnimation(false);
            oLayerAlpha.emplace_back(std::make_tuple(ls.lock(), ls->alpha()[Desktop::View::LS_ALPHA_FADE]->goal()));
            *ls->alpha()[Desktop::View::LS_ALPHA_FADE] = 0.f;
        }
        for (auto& ls : owner->m_layerSurfaceLayers[3]) {
            //ls->startAnimation(false);
            oLayerAlpha.emplace_back(std::make_tuple(ls.lock(), ls->alpha()[Desktop::View::LS_ALPHA_FADE]->goal()));
            *ls->alpha()[Desktop::View::LS_ALPHA_FADE] = 0.f;
        }
    }

    if (!active) {
        hoverTransitions.clear();
        layoutTransitions.clear();
        exitTransitions.clear();
        updatePanelAnimationSpeed(true);
    }

    active = true;

    // panel offset should be handled by swipe event when swiping
    if (!swiping) {
        *curYOffset = 0;
        curSwipeOffset = (config.panelHeight->value() + config.reservedArea->value()) * owner->m_scale;
    }

    updateLayout();
    Hyprspace::RedrawScheduler::request(owner);
}

void CHyprspaceWidget::hide() {
    cancelWorkspaceDrag();
    exitTransitions.clear();
    hoverTransitions.clear();
    resetAutoScroll();
    pressedPreviewWindow = {};
    auto owner = getOwner();
    if (!owner) return;

    // restore layer state
    for (auto& ls : owner->m_layerSurfaceLayers[2]) {
        if (ls->mapped()) {
            auto oAlpha = std::find_if(oLayerAlpha.begin(), oLayerAlpha.end(), [&] (const auto& tuple) {return std::get<0>(tuple) == ls;});
            if (oAlpha != oLayerAlpha.end()) {
                *ls->alpha()[Desktop::View::LS_ALPHA_FADE] = std::get<1>(*oAlpha);
            }
            //ls->startAnimation(true);
        }
    }
    for (auto& ls : owner->m_layerSurfaceLayers[3]) {
        if (ls->mapped()) {
            auto oAlpha = std::find_if(oLayerAlpha.begin(), oLayerAlpha.end(), [&] (const auto& tuple) {return std::get<0>(tuple) == ls;});
            if (oAlpha != oLayerAlpha.end()) {
                *ls->alpha()[Desktop::View::LS_ALPHA_FADE] = std::get<1>(*oAlpha);
            }
            //ls->startAnimation(true);
        }
    }
    oLayerAlpha.clear();

    // restore fullscreen state
    for (auto& fs : prevFullscreen) {
        const auto w = std::get<0>(fs).lock();
        if (!w) continue;
        const auto oFullscreenMode = std::get<1>(fs);
        Fullscreen::controller()->setFullscreenMode(w, oFullscreenMode, std::nullopt, std::nullopt, Fullscreen::FULLSCREEN_MUTATION_TRANSFER);
    }
    prevFullscreen.clear();

    if (active)
        updatePanelAnimationSpeed(false);

    active = false;

    // panel offset should be handled by swipe event when swiping
    if (!swiping) {
        *curYOffset = (config.panelHeight->value() + config.reservedArea->value()) * owner->m_scale;
        curSwipeOffset = -10.;
    }

    updateLayout();
    Hyprspace::RedrawScheduler::schedule(owner);
}

void CHyprspaceWidget::updateConfig() {
    cancelWorkspaceDrag();
    exitTransitions.clear();
    layoutTransitions.clear();
    hoverTransitions.clear();
    resetAutoScroll();
    const auto inheritedAnimation =
        Config::animationTree()
            ->getAnimationPropertyConfig("windows")
            ->pValues.lock();

    curAnimationConfig =
        makeShared<Hyprutils::Animation::SAnimationPropertyConfig>(
            *inheritedAnimation
        );

    curAnimationConfig->pValues = curAnimationConfig;

    updatePanelAnimationSpeed(true);

    scrollAnimationConfig =
        makeShared<Hyprutils::Animation::SAnimationPropertyConfig>(
            *inheritedAnimation
        );

    scrollAnimationConfig->pValues = scrollAnimationConfig;

    scrollAnimationConfig->internalSpeed =
        overviewAnimationSpeed(
            config.animationScrollSpeed->value(),
            inheritedAnimation->internalSpeed
        );

    scrollAnimationConfig->internalBezier =
        overviewAnimationBezier(
            config.animationScrollBezier->value(),
            inheritedAnimation->internalBezier
        );

    Animation::mgr()->createAnimation(
        0.F, curYOffset,
        curAnimationConfig, AVARDAMAGE_ENTIRE
    );

    Animation::mgr()->createAnimation(
        0.F, workspaceScrollOffset,
        scrollAnimationConfig, AVARDAMAGE_ENTIRE
    );
    curYOffset->setValueAndWarp(config.panelHeight->value());
    workspaceScrollOffset->setValueAndWarp(0);
}

bool CHyprspaceWidget::isActive() {
    return active;
}
