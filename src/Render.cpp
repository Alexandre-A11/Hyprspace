#include "SurfaceTracker.hpp"
#include "RedrawScheduler.hpp"
#include <hyprland/src/render/pass/TexPassElement.hpp>
#include <hyprland/src/render/SurfaceBufferUse.hpp>
#include "Overview.hpp"
#include "Globals.hpp"
#include <hyprland/src/desktop/view/window/WindowPresentation.hpp>
#include <hyprland/src/render/Context.hpp>
#include <hyprland/src/helpers/memory/Memory.hpp>
#include <hyprland/src/config/shared/complex/ComplexDataTypes.hpp>
#include <hyprland/src/render/pass/RectPassElement.hpp>
#include <hyprland/src/render/pass/BorderPassElement.hpp>
#include <hyprland/src/render/pass/SurfacePassElement.hpp>
#include <hyprland/src/render/pass/RendererHintsPassElement.hpp>
#include <hyprland/src/state/WorkspaceState.hpp>
#include <hyprland/src/desktop/state/WindowState.hpp>
#include <hyprlang.hpp>
#include <hyprutils/utils/ScopeGuard.hpp>
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <tuple>
#include <hyprland/src/render/Texture.hpp>
#include <hyprland/src/workspace/HLWorkspace.hpp>
#include <hyprland/src/animation/AnimationManager.hpp>
#include <hyprland/src/config/shared/animation/AnimationTree.hpp>
#include <hyprland/src/state/MonitorState.hpp>
#include <climits>
#include <hyprland/src/layout/space/Space.hpp>
#include <hyprland/src/layout/algorithm/Algorithm.hpp>
#include <hyprland/src/layout/algorithm/tiled/dwindle/DwindleAlgorithm.hpp>
#include <hyprland/src/layout/target/Target.hpp>


// Disable render-pass simplification while drawing the overview.
class COverviewNoSimplifyElement final : public IPassElement {
public:
    bool needsLiveBlur(Render::CRenderContext&) override {
        return false;
    }

    bool needsPrecomputeBlur(Render::CRenderContext&) override {
        return false;
    }

    bool disableSimplification(Render::CRenderContext&) override {
        return true;
    }

    bool undiscardable(Render::CRenderContext&) override {
        return true;
    }

    const char* passName() override {
        return "COverviewNoSimplifyElement";
    }

    ePassElementType type() override {
        return EK_CUSTOM;
    }

    std::vector<UP<IPassElement>> draw(
        Render::CRenderContext&
    ) override {
        return {};
    }
};

static Render::CRenderContext* g_overviewContext = nullptr;

static Render::CRenderContext& overviewContext() {
    return g_overviewContext ? *g_overviewContext : g_pHyprRenderer->context();
}

static Render::CRenderPass& overviewPass() {
    return Render::IHyprRenderer::currentPass(overviewContext());
}


static float visualOpacity(double value) {
    if (!std::isfinite(value))
        return 1.F;

    return static_cast<float>(
        std::clamp(value, 0.0, 1.0)
    );
}

static CHyprColor panelBackgroundColor() {
    CHyprColor color = config.panelBaseColor->value();

    color.a *= visualOpacity(
        config.panelOpacity->value()
    );

    return color;
}

static float workspaceWindowOpacity() {
    return visualOpacity(
        config.workspaceWindowOpacity->value()
    );
}

static float workspaceWallpaperOpacity() {
    return visualOpacity(
        config.workspaceWallpaperOpacity->value()
    );
}

static CHyprColor interpolateHoverColor(
    CHyprColor base,
    const CHyprColor& hover,
    double progress
) {
    if (hover.a <= 0.0)
        return base;

    const double t = std::clamp(progress, 0.0, 1.0);

    if (t <= 0.0)
        return base;

    if (t >= 1.0)
        return hover;

    // Interpolate premultiplied channels to avoid
    // unwanted darkening of transparent colors.
    const double alpha =
        base.a * (1.0 - t) + hover.a * t;

    if (alpha > 0.000001) {
        base.r = (base.r * base.a * (1.0 - t) +
                  hover.r * hover.a * t) / alpha;

        base.g = (base.g * base.a * (1.0 - t) +
                  hover.g * hover.a * t) / alpha;

        base.b = (base.b * base.a * (1.0 - t) +
                  hover.b * hover.a * t) / alpha;
    }

    base.a = alpha;
    return base;
}

static CHyprColor workspaceOverlayColor(
    bool activeTile,
    double progress
) {
    const CHyprColor base = activeTile
        ? config.workspaceActiveOverlay->value()
        : config.workspaceInactiveOverlay->value();

    return interpolateHoverColor(
        base,
        config.workspaceHoverOverlay->value(),
        progress
    );
}

static CHyprColor workspaceBackgroundColor(
    bool activeTile,
    double progress
) {
    const CHyprColor base = activeTile
        ? config.workspaceActiveBackground->value()
        : config.workspaceInactiveBackground->value();

    return interpolateHoverColor(
        base,
        config.workspaceHoverBackground->value(),
        progress
    );
}

static int workspaceRadius() {
    return std::clamp<int>(
        config.workspaceRounding->value(), 0, 128
    );
}

static int windowRadius() {
    return std::clamp<int>(
        config.windowRounding->value(), 0, 128
    );
}

static int panelRadius() {
    return std::clamp<int>(
        config.panelRounding->value(), 0, 128
    );
}

static int workspaceBorderWidth(bool active) {
    const auto value = active
        ? config.workspaceActiveBorderSize->value()
        : config.workspaceInactiveBorderSize->value();

    return std::clamp<int>(
        value < 0
            ? config.workspaceBorderSize->value()
            : value,
        0, 64
    );
}

static float g_overviewFade = 1.F;

struct SOverviewFadeGuard {
    float previous = g_overviewFade;

    ~SOverviewFadeGuard() {
        g_overviewFade = previous;
    }
};

void renderRect(CBox box, CHyprColor color, int rounding = 0) {
    CRectPassElement::SRectData rectdata;
    color.a *= g_overviewFade;
    rectdata.color = color;
    rectdata.box = box;
    rectdata.round = rounding;
    overviewPass().add(makeUnique<CRectPassElement>(rectdata));
}

void renderRectWithBlur(CBox box, CHyprColor color, int rounding = 0) {
    CRectPassElement::SRectData rectdata;
    color.a *= g_overviewFade;
    rectdata.color = color;
    rectdata.box = box;
    rectdata.round = rounding;
    rectdata.blur = true;
    overviewPass().add(makeUnique<CRectPassElement>(rectdata));
}

void renderBorder(CBox box, const Config::CGradientValueData& gradient, int size, int rounding = workspaceRadius()) {
    CBorderPassElement::SBorderData data;
    data.box = box;
    data.grad1 = gradient;
    data.round = rounding;
    data.a = g_overviewFade;
    data.borderSize = size;
    overviewPass().add(makeUnique<CBorderPassElement>(data));
}



// Workspace labels use the native Hyprland text renderer.
using WorkspaceLabelKey = std::tuple<
    std::string,
    std::string,
    int,
    int,
    uint64_t
>;

static std::map<
    WorkspaceLabelKey,
    SP<Render::ITexture>
> g_workspaceLabelCache;

void CHyprspaceWidget::clearWorkspaceLabelCache() {
    g_workspaceLabelCache.clear();
}

static int workspaceLabelMode() {
    return std::clamp<int>(
        config.workspaceLabelMode->value(), 0, 3
    );
}

static int workspaceLabelPosition() {
    return std::clamp<int>(
        config.workspaceLabelPosition->value(), 0, 2
    );
}

static int workspaceLabelFontSize() {
    return std::clamp<int>(
        config.workspaceLabelFontSize->value(), 8, 48
    );
}

static int workspaceLabelPadding() {
    return std::clamp<int>(
        config.workspaceLabelPadding->value(), 0, 24
    );
}

// Reserve room for labels outside the miniature.
static double workspaceLabelReserve() {
    if (!workspaceLabelMode() ||
        workspaceLabelPosition() == 1)
        return 0.0;

    return std::ceil(
        workspaceLabelFontSize() * 1.6 +
        2 * workspaceLabelPadding() + 4
    );
}

static SP<Render::ITexture> workspaceLabelTexture(
    const std::string& text,
    const std::string& font,
    int size,
    int width,
    CHyprColor color
) {
    const WorkspaceLabelKey key{
        text, font, size, width, color.getAsHex()
    };

    const auto found = g_workspaceLabelCache.find(key);

    if (found != g_workspaceLabelCache.end())
        return found->second;

    auto texture = g_pHyprRenderer->renderText(
        text, color, size, false, font, width, 400
    );

    if (!texture || !texture->ok())
        return nullptr;

    if (g_workspaceLabelCache.size() >= 128)
        g_workspaceLabelCache.clear();

    g_workspaceLabelCache.emplace(key, texture);
    return texture;
}

static void renderWorkspaceLabel(
    const SOverviewWorkspace& tile,
    PHLWORKSPACE ws,
    const CBox& box,
    const CBox& monitorClip,
    double scale,
    bool activeTile,
    bool hovered,
    const std::string& savedName = {}
) {
    const int mode = workspaceLabelMode();

    if (!mode || scale <= 0)
        return;

    const std::string number = tile.special
        ? "Special"
        : std::to_string(tile.numbered);

    const std::string name = ws
        ? ws->displayName()
        : savedName.empty() ? number : savedName;

    std::string text;

    if (mode == 1) {
        // Numeric display names are local workspace numbers.
        const bool numericName =
            !name.empty() &&
            name.find_first_not_of("0123456789")
                == std::string::npos;

        text = numericName ? name : number;
    } else if (mode == 2) {
        text = name.empty() ? number : name;
    } else {
        text = name.empty() || name == number
            ? number
            : number + " - " + name;
    }

    if (text.empty())
        return;

    // Keep labels on a single line.
    std::replace(text.begin(), text.end(), '\n', ' ');
    std::replace(text.begin(), text.end(), '\r', ' ');

    const double padding =
        workspaceLabelPadding() * scale;

    const int fontSize = std::clamp<int>(
        std::lround(workspaceLabelFontSize() * scale),
        8, 192
    );

    const int maxWidth = static_cast<int>(
        std::floor(box.w - 2 * padding - 8 * scale)
    );

    if (maxWidth < 8)
        return;

    const CHyprColor color = hovered
        ? config.workspaceLabelHoverColor->value()
        : activeTile
            ? config.workspaceLabelActiveColor->value()
            : config.workspaceLabelColor->value();

    if (color.a <= 0)
        return;

    auto texture = workspaceLabelTexture(
        text,
        config.workspaceLabelFontFamily->value(),
        fontSize,
        maxWidth,
        color
    );

    if (!texture ||
        texture->m_size.x <= 0 ||
        texture->m_size.y <= 0)
        return;

    const auto size = texture->m_size;
    const int position = workspaceLabelPosition();
    const double gap = 2 * scale;

    double y = box.y + box.h + gap + padding;

    if (position == 0)
        y = box.y - gap - padding - size.y;
    else if (position == 1)
        y = box.y + box.h - size.y - padding - 4 * scale;

    CBox textBox = {
        box.x + (box.w - size.x) / 2.0,
        y,
        size.x,
        size.y
    };

    CBox background = {
        textBox.x - padding,
        textBox.y - padding,
        textBox.w + 2 * padding,
        textBox.h + 2 * padding
    };

    if (position == 1 &&
        (background.y < box.y ||
         background.y + background.h > box.y + box.h))
        return;

    const CHyprColor backgroundColor =
        config.workspaceLabelBackground->value();

    if (backgroundColor.a > 0) {
        renderRect(
            background,
            backgroundColor,
            std::clamp<int>(
                config.workspaceLabelRounding->value(),
                0, 64
            )
        );
    }

    CTexPassElement::SRenderData data;
    data.tex = texture;
    data.box = textBox;
    data.clipBox = monitorClip;
    data.a = g_overviewFade;
    data.blur = false;

    overviewPass().add(
        makeUnique<CTexPassElement>(data)
    );
}

// Build a pixel-aligned rounded workspace clipping region.
static CRegion roundedWorkspaceRegion(
    const CBox& box, int radius = workspaceRadius()
) {
    const int x = static_cast<int>(std::ceil(box.x));
    const int y = static_cast<int>(std::ceil(box.y));

    const int w =
        static_cast<int>(std::floor(box.x + box.w)) - x;

    const int h =
        static_cast<int>(std::floor(box.y + box.h)) - y;

    CRegion region;

    if (w <= 0 || h <= 0)
        return region;

    const int r = std::clamp(
        radius, 0, std::min(w, h) / 2
    );

    if (r == 0) {
        region.add(x, y, w, h);
        return region;
    }

    if (h > 2 * r)
        region.add(x, y + r, w, h - 2 * r);

    // Bounded single-radius cache; no monitor or surface references.
    static int cachedRadius = -1;
    static std::vector<int> insets;
    if (cachedRadius != r) {
        insets.resize(r);
        for (int row = 0; row < r; ++row) {
            const double dy = r - row - 0.5;
            insets[row] = static_cast<int>(std::ceil(
                r - std::sqrt(std::max(0.0, r * r - dy * dy))));
        }
        cachedRadius = r;
    }
    for (int row = 0; row < r; ++row) {
        const int inset = insets[row];

        const int width = w - 2 * inset;

        if (width <= 0)
            continue;

        region.add(x + inset, y + row, width, 1);
        region.add(x + inset, y + h - row - 1, width, 1);
    }

    return region;
}

// Preserve native surface rendering while clipping its output.
static void addRoundedSurface(
    const CSurfacePassElement::SRenderData& data
) {
    const auto region = roundedWorkspaceRegion(data.clipBox);

    if (!region.empty())
        Hyprspace::SurfaceTracker::markRendered(
            data.surface, data.pMonitor.lock()
        );

    region.forEachRect([&](const auto& rect) {
        auto clipped = data;

        clipped.clipBox = CBox{
            static_cast<double>(rect.x1),
            static_cast<double>(rect.y1),
            static_cast<double>(rect.x2 - rect.x1),
            static_cast<double>(rect.y2 - rect.y1)
        };

        overviewPass().add(
            makeUnique<CSurfacePassElement>(clipped)
        );
    });
}

void renderWindowStub(PHLWINDOW pWindow, PHLMONITOR pMonitor, PHLWORKSPACE pWorkspaceOverride, CBox rectOverride, CBox clipBox, const Time::steady_tp& time) {
    if (!pWindow || !pMonitor || !pWorkspaceOverride) return;
    if (!pWindow->mapped() || !pWindow->wlSurface() || !pWindow->wlSurface()->resource()) return;

    Render::SRenderModifData renderModif;

    const auto oRealPosition = pWindow->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT);
    const auto oSize = pWindow->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT);
    const float    logicalW = std::max((float)oSize.x, 5.F);
    const float    scaleMod = rectOverride.w / std::max(logicalW * pMonitor->m_scale, 5.F);
    if (!(scaleMod > 0.F) || !(rectOverride.w > 0 && rectOverride.h > 0)) return;

    const Vector2D logicalTL = oRealPosition + pWindow->presentation().floatingOffset();
    const Vector2D scaledTL  = (logicalTL - pMonitor->m_position) * pMonitor->m_scale;
    const Vector2D translate = rectOverride.pos() / scaleMod - scaledTL;

    renderModif.modifs.push_back(std::make_pair(Render::SRenderModifData::eRenderModifType::RMOD_TYPE_TRANSLATE, std::any(translate)));
    renderModif.modifs.push_back(std::make_pair(Render::SRenderModifData::eRenderModifType::RMOD_TYPE_SCALE, std::any(scaleMod)));
    renderModif.enabled = true;

    overviewPass().add(makeUnique<CRendererHintsPassElement>(CRendererHintsPassElement::SData{.renderModif = renderModif}));
    Hyprutils::Utils::CScopeGuard x([] {
        overviewPass().add(makeUnique<CRendererHintsPassElement>(CRendererHintsPassElement::SData{.renderModif = Render::SRenderModifData{}}));
    });

    CSurfacePassElement::SRenderData renderdata = {pMonitor, time};
    renderdata.pos                  = oRealPosition + pWindow->presentation().floatingOffset();
    renderdata.w                    = std::max(oSize.x, 5.0);
    renderdata.h                    = std::max(oSize.y, 5.0);
    renderdata.surface              = pWindow->wlSurface()->resource();
    renderdata.dontRound            = Fullscreen::controller()->isFullscreen(pWindow, Fullscreen::FSMODE_FULLSCREEN);
    renderdata.fadeAlpha            = 1.F;
    renderdata.alpha                = 0.999F * workspaceWindowOpacity() * g_overviewFade;
    renderdata.decorate             = false;
    renderdata.rounding             = renderdata.dontRound ? 0 : windowRadius();
    renderdata.roundingPower        = renderdata.dontRound ? 2.0F : pWindow->presentation().roundingPower();
    renderdata.blur                 = false;
    renderdata.pWindow              = pWindow;
    renderdata.clipBox              = clipBox;
    renderdata.useNearestNeighbor   = false;
    renderdata.squishOversized      = true;
    renderdata.surfaceCounter       = 0;

    pWindow->wlSurface()->resource()->breadthfirst(
        [&renderdata, &pWindow](SP<CWLSurfaceResource> s, const Vector2D& offset, void* data) {
            if (!s || !s->m_current.texture)
                return;

            if (s->m_current.size.x < 1 || s->m_current.size.y < 1)
                return;

            renderdata.localPos    = offset;
            renderdata.texture     = s->m_current.texture;
            renderdata.surface     = s;
            renderdata.mainSurface = s == pWindow->wlSurface()->resource();
            addRoundedSurface(renderdata);
            renderdata.surfaceCounter++;
        },
        nullptr);
}

void renderLayerStub(PHLLS pLayer, PHLMONITOR pMonitor, CBox rectOverride, CBox clipBox, const Time::steady_tp& time, float opacity = 1.F) {
    if (!pLayer || !pMonitor) return;

    if (!pLayer->mapped() || !pLayer->m_layerSurface || !pLayer->wlSurface() || !pLayer->wlSurface()->resource()) return;

    Vector2D oRealPosition = pLayer->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT);
    Vector2D oSize = pLayer->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT);

    const float curScaling = rectOverride.w / (oSize.x);
    if (!(curScaling > 0.F) || !(rectOverride.w > 0 && rectOverride.h > 0)) return;

    Render::SRenderModifData renderModif;

    renderModif.modifs.push_back(std::make_pair(Render::SRenderModifData::eRenderModifType::RMOD_TYPE_TRANSLATE, std::any(pMonitor->m_position + (rectOverride.pos() / curScaling) - oRealPosition)));
    renderModif.modifs.push_back(std::make_pair(Render::SRenderModifData::eRenderModifType::RMOD_TYPE_SCALE, std::any(curScaling)));
    renderModif.enabled = true;

    overviewPass().add(makeUnique<CRendererHintsPassElement>(CRendererHintsPassElement::SData{.renderModif = renderModif}));
    Hyprutils::Utils::CScopeGuard x([] {
        overviewPass().add(makeUnique<CRendererHintsPassElement>(CRendererHintsPassElement::SData{.renderModif = Render::SRenderModifData{}}));
    });

    CSurfacePassElement::SRenderData renderdata = {pMonitor, time, oRealPosition};
    renderdata.fadeAlpha                        = 1.F;
    renderdata.alpha                            = 0.999F * opacity * g_overviewFade;
    renderdata.blur                             = false;
    renderdata.surface                          = pLayer->wlSurface()->resource();
    renderdata.decorate                         = false;
    renderdata.w                                = oSize.x;
    renderdata.h                                = oSize.y;
    renderdata.pLS                              = pLayer;
    renderdata.clipBox                          = clipBox;
    renderdata.surfaceCounter                   = 0;

    pLayer->wlSurface()->resource()->breadthfirst(
        [&renderdata, &pLayer](SP<CWLSurfaceResource> s, const Vector2D& offset, void* data) {
            if (!s || !s->m_current.texture)
                return;

            if (s->m_current.size.x < 1 || s->m_current.size.y < 1)
                return;

            renderdata.localPos    = offset;
            renderdata.texture     = s->m_current.texture;
            renderdata.surface     = s;
            renderdata.mainSurface = s == pLayer->wlSurface()->resource();
            addRoundedSurface(renderdata);
            renderdata.surfaceCounter++;
        },
        &renderdata);
}

// NOTE: rects and clipbox positions are relative to the monitor, while damagebox and layers are not, what the fuck? xd
// Shared renderer for native and overview window dragging.

// Select the nearest edge using normalized coordinates.
static bool interactiveSplitHorizontal(
    const CBox& area,
    const Vector2D& point
) {
    if (area.w <= 0 || area.h <= 0)
        return area.w > area.h;

    const double x = std::clamp(
        (point.x - area.x) / area.w, 0.0, 1.0
    );

    const double y = std::clamp(
        (point.y - area.y) / area.h, 0.0, 1.0
    );

    return std::abs(x - 0.5) >= std::abs(y - 0.5);
}

static bool renderDraggedSurfaces(
    Render::CRenderContext& ctx,
    PHLMONITOR destination,
    PHLWINDOW window,
    const CBox& dragBox,
    const CBox& monitorClip,
    float opacity = 0.95F,
    bool roundedClip = false
) {
    if (!window || !window->mapped() ||
        !window->wlSurface() ||
        !window->wlSurface()->resource())
        return false;

    const auto root = window->wlSurface()->resource();

    const auto size = window->size(
        Desktop::View::IGeometric::GEOMETRIC_CURRENT
    );

    if (size.x <= 0 || size.y <= 0)
        return false;

    const double scaleX = dragBox.w / size.x;
    const double scaleY = dragBox.h / size.y;

    bool rendered = false;

    root->breadthfirst(
        [&](SP<CWLSurfaceResource> surface,
            const Vector2D& offset, void*) {

            if (!surface || !surface->m_current.texture)
                return;

            const auto surfaceSize = surface->m_current.size;

            if (surfaceSize.x < 1 || surfaceSize.y < 1)
                return;

            CBox box = dragBox;

            if (surface != root) {
                box = {
                    dragBox.x + offset.x * scaleX,
                    dragBox.y + offset.y * scaleY,
                    surfaceSize.x * scaleX,
                    surfaceSize.y * scaleY
                };
            }

            if (surface->m_current.buffer &&
                !surface->m_current.buffer->isSynchronous()) {
                Render::addSurfaceBufferUse(
                    ctx.m_usedAsyncBuffers,
                    surface,
                    surface->m_current.buffer
                );
            }

            CTexPassElement::SRenderData data;
            data.tex = surface->m_current.texture;
            data.surface = surface;
            data.box = box;
            data.a = opacity *
                (roundedClip ? g_overviewFade : 1.F);
            data.round = surface == root ? windowRadius() : 0;
            data.clipBox = monitorClip;

            if (roundedClip) {
                data.clipRegion =
                    roundedWorkspaceRegion(monitorClip);

                if (data.clipRegion.empty())
                    return;
            }
            data.blur = false;

            Render::IHyprRenderer::currentPass(ctx).add(
                makeUnique<CTexPassElement>(data)
            );

            Hyprspace::SurfaceTracker::markRendered(
                surface, destination
            );

            rendered = true;
        },
        nullptr
    );

    return rendered;
}

static double dragPreviewScaleMultiplier() {
    const double value = config.dragPreviewScale->value();

    if (!std::isfinite(value))
        return 1.0;

    return std::clamp(value, 0.25, 2.0);
}

static float dragCursorOpacity() {
    const double value = config.dragPreviewOpacity->value();

    if (!std::isfinite(value))
        return 0.95F;

    return static_cast<float>(
        std::clamp(value, 0.0, 1.0)
    );
}

static float dragDestinationOpacity() {
    const double value = config.dragDestinationOpacity->value();

    if (!std::isfinite(value))
        return 0.50F;

    return static_cast<float>(
        std::clamp(value, 0.0, 1.0)
    );
}

static float dragGhostOpacity() {
    const double value = config.dragGhostOpacity->value();

    if (!std::isfinite(value))
        return 0.50F;

    return static_cast<float>(
        std::clamp(value, 0.0, 1.0)
    );
}

// Shared native drag animation.
static SP<Hyprutils::Animation::SAnimationPropertyConfig>
    g_nativeDragAnimationConfig;

static PHLANIMVAR<float> g_nativeDragScale;
static PHLANIMVAR<float> g_dragPreviewOpacity;
static bool g_destinationPreviewVisible = false;

void CHyprspaceWidget::updateNativeDragConfig() {
    const auto node =
        Config::animationTree()
            ->getAnimationPropertyConfig("windows");

    if (!node)
        return;

    const auto inherited = node->pValues.lock();

    if (!inherited)
        return;

    if (!g_nativeDragAnimationConfig) {
        g_nativeDragAnimationConfig =
            makeShared<Hyprutils::Animation::SAnimationPropertyConfig>(
                *inherited
            );
    } else {
        *g_nativeDragAnimationConfig = *inherited;
    }

    g_nativeDragAnimationConfig->pValues =
        g_nativeDragAnimationConfig;

    const double speed = config.animationDragSpeed->value();

    if (std::isfinite(speed) && speed > 0)
        g_nativeDragAnimationConfig->internalSpeed = speed;

    g_nativeDragAnimationConfig->internalBezier =
        overviewAnimationBezier(
            config.animationDragBezier->value(),
            inherited->internalBezier,
            false
        );
}

void CHyprspaceWidget::initNativeDragAnimation() {
    updateNativeDragConfig();

    const auto animationConfig = g_nativeDragAnimationConfig;

    if (!animationConfig)
        return;

    Animation::mgr()->createAnimation(
        1.F,
        g_nativeDragScale,
        animationConfig,
        AVARDAMAGE_NONE
    );

    Animation::mgr()->createAnimation(
        1.F,
        g_dragPreviewOpacity,
        animationConfig,
        AVARDAMAGE_NONE
    );

    g_dragPreviewOpacity->setUpdateCallback(
        [](auto) {
            for (const auto& monitor :
                 State::monitorState()->monitors()) {
                if (!monitor || !monitor->m_enabled ||
                    !monitor->m_output)
                    continue;

                Hyprspace::RedrawScheduler::request(monitor);
            }
        }
    );

    g_nativeDragScale->setUpdateCallback(
        [](auto) {
            for (const auto& monitor :
                 State::monitorState()->monitors()) {
                if (!monitor || !monitor->m_enabled ||
                    !monitor->m_output)
                    continue;

                Hyprspace::RedrawScheduler::request(monitor);
            }
        }
    );
}

static float dragPreviewOpacity(bool hidden) {
    const float target = hidden ? 0.F : 1.F;

    if (!g_dragPreviewOpacity)
        return target;

    if (!config.dragOpacityAnimation->value()) {
        if (g_dragPreviewOpacity->value() != target ||
            g_dragPreviewOpacity->goal() != target)
            g_dragPreviewOpacity->setValueAndWarp(target);

        return target;
    }

    if (g_dragPreviewOpacity->goal() != target)
        *g_dragPreviewOpacity = target;

    return std::clamp(
        g_dragPreviewOpacity->value(), 0.F, 1.F
    );
}

void CHyprspaceWidget::resetNativeDragAnimation() {
    g_destinationPreviewVisible = false;

    if (g_dragPreviewOpacity)
        g_dragPreviewOpacity->setValueAndWarp(1.F);

    if (g_nativeDragScale)
        g_nativeDragScale->setValueAndWarp(1.F);
}

void CHyprspaceWidget::destroyNativeDragAnimation() {
    g_destinationPreviewVisible = false;

    if (g_dragPreviewOpacity) {
        g_dragPreviewOpacity->resetAllCallbacks();
        g_dragPreviewOpacity.reset();
    }

    if (g_nativeDragScale) {
        g_nativeDragScale->resetAllCallbacks();
        g_nativeDragScale.reset();
    }

    g_nativeDragAnimationConfig.reset();
}

bool CHyprspaceWidget::updateNativeDragAnimation(
    float target
) {
    if (!g_nativeDragScale)
        return target < 1.F;

    target = std::clamp(target, 0.05F, 1.F);

    if (!config.dragScaleAnimation->value()) {
        if (g_nativeDragScale->value() != target ||
            g_nativeDragScale->goal() != target)
            g_nativeDragScale->setValueAndWarp(target);

        return target < 1.F;
    }

    if (g_nativeDragScale->goal() != target)
        *g_nativeDragScale = target;

    return target < 1.F ||
        g_nativeDragScale->isBeingAnimated() ||
        g_nativeDragScale->value() < 0.999F;
}

static double layoutValue(int value) {
    return std::max<double>(
        0.0,
        value < 0
            ? config.workspaceMargin->value()
            : value
    );
}

static double panelPaddingX() {
    return layoutValue(config.panelPaddingX->value());
}

static double panelPaddingY() {
    return layoutValue(config.panelPaddingY->value());
}

static double workspaceGap() {
    return layoutValue(config.workspaceGap->value());
}

static double workspaceContentHeight() {
    const double available = std::max<double>(
        0.0,
        config.panelHeight->value() -
            2.0 * panelPaddingY() -
            workspaceLabelReserve()
    );

    const double requested =
        config.workspaceHeight->value();

    return requested <= 0
        ? available
        : std::min(requested, available);
}

static double effectivePanelPaddingY() {
    return std::max<double>(
        0.0,
        (
            config.panelHeight->value() -
            workspaceContentHeight() -
            workspaceLabelReserve()
        ) / 2.0
    );
}

void CHyprspaceWidget::resetAutoScroll() {
    autoScrollLastFrame = {};
}

void CHyprspaceWidget::updateAutoScroll() {
    const auto owner = getOwner();

    if (!active || !owner ||
        !config.autoScroll->value() ||
        !workspaceScrollOffset ||
        owner->m_scale <= 0 ||
        scrollMaximum <= scrollMinimum) {
        resetAutoScroll();
        return;
    }

    const auto cursor =
        g_pInputManager->getMouseCoordsInternal();

    if (State::monitorState()->query().vec(cursor).run()
            != owner ||
        !containsScrollPanel(cursor)) {
        resetAutoScroll();
        return;
    }

    const auto displacement =
        cursor - previewPressPosition;

    const bool previewDragging =
        hasPreviewDrag() &&
        displacement.x * displacement.x +
        displacement.y * displacement.y > 36.0;

    if (!(hasNativeDrag() ||
        (workspaceDragCaptured &&
         workspaceDragMoved &&
         workspaceDragSource)) && !previewDragging) {
        resetAutoScroll();
        return;
    }

    const double configuredSpeed =
        config.autoScrollSpeed->value();

    const double speed = std::isfinite(configuredSpeed)
        ? std::clamp(configuredSpeed, 0.0, 4000.0)
        : 600.0;

    const double width =
        owner->m_transformedSize.x / owner->m_scale;

    const double edge = std::clamp<double>(
        config.autoScrollEdgeSize->value(),
        0.0,
        std::max(0.0, width / 2.0)
    );

    if (speed <= 0 || edge <= 0) {
        resetAutoScroll();
        return;
    }

    const double x = cursor.x - owner->m_position.x;

    double direction = 0.0;
    double intensity = 0.0;

    if (x >= 0 && x < edge) {
        direction = 1.0;
        intensity = 1.0 - x / edge;
    } else if (x <= width && x > width - edge) {
        direction = -1.0;
        intensity = 1.0 - (width - x) / edge;
    } else {
        resetAutoScroll();
        return;
    }

    if (!config.autoScrollAcceleration->value())
        intensity = 1.0;

    const double current = std::clamp<double>(
        workspaceScrollOffset->value(),
        scrollMinimum,
        scrollMaximum
    );

    const double remaining = direction > 0
        ? scrollMaximum - current
        : current - scrollMinimum;

    if (remaining <= 0.01) {
        const float boundary = static_cast<float>(
            direction > 0
                ? scrollMaximum
                : scrollMinimum
        );

        if (workspaceScrollOffset->value() != boundary ||
            workspaceScrollOffset->goal() != boundary)
            workspaceScrollOffset->setValueAndWarp(boundary);

        resetAutoScroll();
        return;
    }

    const auto now = std::chrono::steady_clock::now();

    double elapsed = 0.0;

    if (autoScrollLastFrame !=
            std::chrono::steady_clock::time_point{}) {
        elapsed = std::clamp(
            std::chrono::duration<double>(
                now - autoScrollLastFrame
            ).count(),
            0.0,
            0.05
        );
    }

    autoScrollLastFrame = now;

    const double target = std::clamp(
        current + direction * intensity *
            speed * elapsed * owner->m_scale,
        scrollMinimum,
        scrollMaximum
    );

    const float next = static_cast<float>(target);

    if (workspaceScrollOffset->value() != next ||
        workspaceScrollOffset->goal() != next)
        workspaceScrollOffset->setValueAndWarp(next);

    // Continue scrolling even when the pointer is stationary.
    Hyprspace::RedrawScheduler::request(owner);
}

float CHyprspaceWidget::nativeDragTargetScale() {
    const auto owner = getOwner();

    if (!owner || owner->m_transformedSize.y <= 0)
        return 1.F;

    return static_cast<float>(std::clamp(
        workspaceContentHeight() * owner->m_scale /
            owner->m_transformedSize.y *
            dragPreviewScaleMultiplier(),
        0.05,
        1.0
    ));
}

bool CHyprspaceWidget::containsNativeDragPanel(
    Vector2D coords
) {
    if (!active || !getOwner())
        return false;

    for (const auto& [tile, box] : workspaceBoxes) {
        if (box.containsPoint(coords))
            return true;
    }

    for (const auto& [id, box] : insertionBoxes) {
        if (box.containsPoint(coords))
            return true;
    }

    return false;
}

bool CHyprspaceWidget::drawScaledNativeDrag(
    Render::CRenderContext& ctx,
    PHLWINDOW window
) {
    const auto owner = getOwner();

    if (!active || !owner || !window ||
        !window->mapped())
        return false;

    const auto cursor =
        g_pInputManager->getMouseCoordsInternal();

    if (!window->wlSurface() ||
        !window->wlSurface()->resource())
        return false;

    const auto position =
        window->position(
            Desktop::View::IGeometric::GEOMETRIC_CURRENT
        ) + window->presentation().floatingOffset();

    const auto size =
        window->size(
            Desktop::View::IGeometric::GEOMETRIC_CURRENT
        );

    if (size.x <= 0 || size.y <= 0)
        return false;

    const double scale = g_nativeDragScale
        ? std::clamp(
            static_cast<double>(g_nativeDragScale->value()),
            0.05,
            1.0
        )
        : nativeDragTargetScale();

    const auto grabOffset = cursor - position;

    const auto visualPosition =
        cursor - grabOffset * scale;

    const CBox dragBox = {
        (visualPosition - owner->m_position)
            * owner->m_scale,
        size * scale * owner->m_scale
    };

    const CBox monitorClip = {
        {0, 0},
        owner->m_transformedSize
    };

    const float opacity =
        dragPreviewOpacity(g_destinationPreviewVisible);

    if (opacity * dragCursorOpacity() <= 0.005F)
        return true;

    return renderDraggedSurfaces(
        ctx, owner, window, dragBox, monitorClip,
        dragCursorOpacity() * opacity
    );
}

// Render a live workspace preview without registering input boxes.
static void renderWorkspaceDragTile(
    Render::CRenderContext& ctx,
    PHLWORKSPACE ws,
    PHLMONITOR source,
    PHLMONITOR destination,
    const CBox& box,
    const CBox& monitorClip,
    const Time::steady_tp& time
) {
    if (!ws || !source || !destination ||
        source->m_size.x <= 0 ||
        source->m_size.y <= 0 ||
        box.w <= 0 || box.h <= 0)
        return;

    const double scale = box.w / source->m_size.x;
    const bool activeTile = source->m_activeWorkspace == ws;

    renderRect(
        box,
        workspaceBackgroundColor(activeTile, 1.0),
        workspaceRadius()
    );

    auto drawLayers = [&](int layer, float opacity) {
        for (const auto& ref : source->m_layerSurfaceLayers[layer]) {
            const auto ls = ref.lock();

            if (!ls)
                continue;

            const CBox layerBox = {
                box.pos() +
                    (ls->position(
                        Desktop::View::IGeometric::GEOMETRIC_CURRENT
                    ) - source->m_position) * scale,
                ls->size(
                    Desktop::View::IGeometric::GEOMETRIC_CURRENT
                ) * scale
            };

            renderLayerStub(
                ls, destination, layerBox, box, time, opacity
            );
        }
    };

    if (!config.hideBackgroundLayers->value()) {
        drawLayers(0, workspaceWallpaperOpacity());
        drawLayers(1, workspaceWallpaperOpacity());
    }

    auto drawWindow = [&](PHLWINDOW window) {
        if (!window || !window->mapped() ||
            window->m_workspace != ws)
            return;

        const CBox windowBox = {
            box.pos() +
                (window->position(
                    Desktop::View::IGeometric::GEOMETRIC_CURRENT
                ) - source->m_position) * scale,
            window->size(
                Desktop::View::IGeometric::GEOMETRIC_CURRENT
            ) * scale
        };

        if (windowBox.w <= 0 || windowBox.h <= 0)
            return;

        renderDraggedSurfaces(
            ctx, destination, window, windowBox, box,
            workspaceWindowOpacity(), true
        );
    };

    const auto focused = ws->getLastFocusedWindow();

    for (const auto& window : Desktop::windowState()->windows()) {
        if (window && !window->isFloating())
            drawWindow(window);
    }

    for (const auto& window : Desktop::windowState()->windows()) {
        if (window && window->isFloating() && window != focused)
            drawWindow(window);
    }

    if (focused && focused->isFloating())
        drawWindow(focused);

    if (!activeTile || !config.hideRealLayers->value()) {
        if (!config.hideTopLayers->value())
            drawLayers(2, 1.F);

        if (!config.hideOverlayLayers->value())
            drawLayers(3, 1.F);
    }

    const auto overlay = workspaceOverlayColor(activeTile, 1.0);

    if (overlay.a > 0)
        renderRect(box, overlay, workspaceRadius());

    const int hoverWidth = std::clamp<int>(
        config.workspaceHoverBorderSize->value(), 0, 64
    );

    if (hoverWidth > 0 &&
        CHyprColor(config.workspaceHoverBorder->value()).a > 0) {
        renderBorder(
            box,
            Config::CGradientValueData(
                config.workspaceHoverBorder->value()
            ),
            hoverWidth
        );
    } else {
        const int width = workspaceBorderWidth(activeTile);

        const auto color = activeTile
            ? config.workspaceActiveBorder->value()
            : config.workspaceInactiveBorder->value();

        if (width > 0 && CHyprColor(color).a > 0)
            renderBorder(
                box, Config::CGradientValueData(color), width
            );
    }

    const auto id = ws->numberedID();

    if (id) {
        const SOverviewWorkspace tile{
            .special = false,
            .numbered = *id
        };

        renderWorkspaceLabel(
            tile, ws, box, monitorClip,
            destination->m_scale, activeTile, true
        );
    }
}

void CHyprspaceWidget::draw(Render::CRenderContext& ctx) {
    const SOverviewFadeGuard fadeGuard;
    g_overviewFade = 1.F;
    g_overviewContext = &ctx;
    Hyprutils::Utils::CScopeGuard resetContext([] { g_overviewContext = nullptr; });

    workspaceBoxes.clear();
    workspaceDragReferenceBoxes.clear();
    windowBoxes.clear();
    insertionBoxes.clear();

    const auto previewOwner = getOwner();

    if (previewOwner &&
        State::monitorState()->query().vec(
            g_pInputManager->getMouseCoordsInternal()
        ).run() == previewOwner) {
        g_destinationPreviewVisible = false;
    }

    if (!hasNativeDrag() && !hasPreviewDrag()) {
        g_destinationPreviewVisible = false;

        if (g_dragPreviewOpacity &&
            g_dragPreviewOpacity->goal() != 1.F)
            g_dragPreviewOpacity->setValueAndWarp(1.F);
    }

    auto owner = getOwner();

    if (!owner) return;

    if (!active && !curYOffset->isBeingAnimated()) {
        Hyprspace::SurfaceTracker::clearMonitor(owner);
        return;
    }

    Hyprspace::SurfaceTracker::beginRender(owner);

    overviewPass().add(
        makeUnique<COverviewNoSimplifyElement>()
    );

    // Full-monitor clip in monitor-local coords. Never use default CBox() to "clear" clipBox —
    // hyprutils::CBox() only sets w/h to 0 and leaves x/y uninitialized, which corrupts scissor state.
    const CBox monitorClip = {{0, 0}, owner->m_transformedSize};

    const auto time = Time::steadyNow();

    // Request blur only when the overview needs it.
    // Preserve blur requests from other compositor components.
    if (!config.disableBlur->value())
        owner->m_blurFBShouldRender = true;

    int bottomInvert = 1;
    if (config.onBottom->value()) bottomInvert = -1;

    if (config.animationFade->value() &&
        (active
            ? config.animationFadeOpen->value()
            : config.animationFadeClose->value())) {

        const double height =
            (config.panelHeight->value() +
             config.reservedArea->value()) *
            owner->m_scale;

        const double offset = curYOffset->value();

        if (height > 0.0 && std::isfinite(offset)) {
            g_overviewFade = static_cast<float>(
                std::clamp(
                    1.0 - offset / height,
                    0.0, 1.0
                )
            );
        }
    }

    // Background box
    CBox widgetBox = {owner->m_position.x, owner->m_position.y + (config.onBottom->value() * (owner->m_transformedSize.y - ((config.panelHeight->value() + config.reservedArea->value()) * owner->m_scale))) - (bottomInvert * curYOffset->value()), owner->m_transformedSize.x, (config.panelHeight->value() + config.reservedArea->value()) * owner->m_scale}; //TODO: update size on monitor change

    // set widgetBox relative to current monitor for rendering panel
    widgetBox.x -= owner->m_position.x;
    widgetBox.y -= owner->m_position.y;

    overviewContext().m_data.clipBox = monitorClip;

    if (!config.disableBlur->value()) {
        renderRectWithBlur(widgetBox, panelBackgroundColor(), panelRadius());
    }
    else {
        renderRect(widgetBox, panelBackgroundColor(), panelRadius());
    }

    // Panel Border
    if (config.panelBorderWidth->value() > 0) {
        // Border box
        CBox borderBox = {widgetBox.x, owner->m_position.y + (config.onBottom->value() * owner->m_transformedSize.y) + (config.panelHeight->value() + config.reservedArea->value() - curYOffset->value() * owner->m_scale) * bottomInvert, owner->m_transformedSize.x, static_cast<double>(config.panelBorderWidth->value())};
        borderBox.y -= owner->m_position.y;

        renderRect(borderBox, config.panelBorderColor->value());
    }


    // unscaled and relative to owner
    //CBox damageBox = {0, (Config::onBottom * (owner->m_transformedSize.y - ((Config::panelHeight + Config::reservedArea)))) - (bottomInvert * curYOffset->value()), owner->m_transformedSize.x, (Config::panelHeight + Config::reservedArea) * owner->m_scale};

    //owner->addDamage(damageBox);
    // Keep full damage during transitions and interactive operations.
    if (curYOffset->isBeingAnimated() ||
        workspaceScrollOffset->isBeingAnimated() || isSwiping() ||
        hasNativeDrag() || hasPreviewDrag() || hasWorkspaceDragCapture())
        Hyprspace::RedrawScheduler::request(owner);

    // the list of workspaces to show
    std::vector<SOverviewWorkspace> workspaces;

    if (config.showSpecialWorkspace->value())
        workspaces.push_back({.special = true});

    // find the lowest and highest numbered id to determine which empty workspaces to insert
    int lowestID = INT_MAX;
    int highestID = 1;
    for (auto& ws : State::workspaceState()->workspaces()) {
        if (!ws || !ws->m_monitor || ws->m_monitor->m_id != ownerID)
            continue;
        const auto id = ws->numberedID();
        if (!id || *id < 1)
            continue;
        workspaces.push_back({.special = false, .numbered = *id});
        if (highestID < static_cast<int>(*id)) highestID = static_cast<int>(*id);
        if (lowestID > static_cast<int>(*id)) lowestID = static_cast<int>(*id);
    }

    // include empty workspaces that are between non-empty ones
    if (config.showEmptyWorkspace->value()) {
        int wsIDStart = 1;
        int wsIDEnd = highestID;

        // hyprsplit/split-monitor-workspaces compatibility
        if (numWorkspaces > 0) {
            wsIDStart = std::min<int>(numWorkspaces * ownerID + 1, lowestID);
            wsIDEnd = std::max<int>(numWorkspaces * ownerID + 1, highestID); // always show the initial workspace for current monitor
        }

        for (int i = wsIDStart; i <= wsIDEnd; i++) {
            if (findNumberedWorkspace(static_cast<Workspace::WorkspaceIDContainer>(i)) == nullptr)
                workspaces.push_back({.special = false, .numbered = static_cast<Workspace::WorkspaceIDContainer>(i)});
        }
    }

    // add a new empty workspace at last
    if (config.showNewWorkspace->value()) {
        while (findNumberedWorkspace(static_cast<Workspace::WorkspaceIDContainer>(highestID)) != nullptr)
            highestID++;
        workspaces.push_back({.special = false, .numbered = static_cast<Workspace::WorkspaceIDContainer>(highestID)});
    }

    std::sort(workspaces.begin(), workspaces.end(), [](const SOverviewWorkspace& a, const SOverviewWorkspace& b) {
        if (a.special != b.special)
            return a.special;
        return a.numbered < b.numbered;
    });

    // render workspace boxes
    int wsCount = workspaces.size();
    double monitorSizeScaleFactor = (workspaceContentHeight() / owner->m_transformedSize.y) * owner->m_scale; // scale box with panel height
    double workspaceBoxW = owner->m_transformedSize.x * monitorSizeScaleFactor;
    double workspaceBoxH = owner->m_transformedSize.y * monitorSizeScaleFactor;
    double workspaceGroupWidth = workspaceBoxW * wsCount + (workspaceGap() * owner->m_scale) * std::max(0, wsCount - 1);
    const double paddingX =
        panelPaddingX() * owner->m_scale;

    const double availableWidth =
        std::max(0.0, widgetBox.w - 2.0 * paddingX);

    // Cross-monitor workspace drag context.
    const bool workspaceDragInProgress =
        active &&
        workspaceDragCaptured &&
        workspaceDragMoved &&
        workspaceDragSource;

    const auto workspaceDragCursor =
        g_pInputManager->getMouseCoordsInternal();

    const auto workspaceDragOrigin = workspaceDragInProgress
        ? workspaceDragSource->m_monitor.lock()
        : PHLMONITOR{};

    const auto workspaceDragCursorMonitor =
        State::monitorState()->query().vec(
            workspaceDragCursor
        ).run();

    const bool incomingWorkspaceDrag =
        workspaceDragInProgress &&
        workspaceDragOrigin &&
        workspaceDragOrigin != owner &&
        workspaceDragCursorMonitor == owner &&
        containsScrollPanel(workspaceDragCursor);

    // Allow scrolling through the additional predicted slot,
    // without changing the logical reference geometry.
    const double predictedExtraWidth = incomingWorkspaceDrag
        ? workspaceBoxW +
            (wsCount > 0
                ? workspaceGap() * owner->m_scale
                : 0.0)
        : 0.0;

    const double overflow =
        std::max(
            0.0,
            workspaceGroupWidth +
                predictedExtraWidth - availableWidth
        );

    if (config.centerAligned->value()) {
        scrollMinimum = -overflow / 2.0;
        scrollMaximum = overflow / 2.0;
    } else {
        scrollMinimum = -overflow;
        scrollMaximum = 0.0;
    }

    updateAutoScroll();

    const float boundedGoal = static_cast<float>(
        std::clamp<double>(
            workspaceScrollOffset->goal(),
            scrollMinimum,
            scrollMaximum
        )
    );

    if (workspaceScrollOffset->goal() != boundedGoal)
        *workspaceScrollOffset = boundedGoal;

    const double scrollPosition = std::clamp<double>(
        workspaceScrollOffset->value(),
        scrollMinimum,
        scrollMaximum
    );

    double curWorkspaceRectOffsetX =
        config.centerAligned->value()
            ? scrollPosition + widgetBox.w / 2.0 -
                workspaceGroupWidth / 2.0
            : scrollPosition + paddingX;
    double curWorkspaceRectOffsetY = !config.onBottom->value() ? (((config.reservedArea->value() + effectivePanelPaddingY()) * owner->m_scale) - curYOffset->value()) : (owner->m_transformedSize.y - ((config.reservedArea->value() + effectivePanelPaddingY()) * owner->m_scale) - workspaceBoxH + curYOffset->value());
    if (workspaceLabelMode() &&
        workspaceLabelPosition() == 0) {
        curWorkspaceRectOffsetY +=
            workspaceLabelReserve() * owner->m_scale;
    }



    if (!(workspaceBoxW > 0 && workspaceBoxH > 0)) return;

    const bool hadWorkspaceLayout =
        !layoutTransitions.empty();

    const auto layoutNow = std::chrono::steady_clock::now();

    // Expire completed or invalid release transitions.
    if (workspaceReleaseTransition.identity != 0) {
        const auto workspace =
            workspaceReleaseTransition.workspace.lock();

        const double duration =
            workspaceReleaseTransition.duration;

        const double elapsed =
            std::chrono::duration<double, std::milli>(
                layoutNow - workspaceReleaseTransition.started
            ).count();

        if (!workspace ||
            !workspace->m_monitor.lock() ||
            !config.workspaceLayoutAnimation->value() ||
            !std::isfinite(duration) ||
            duration <= 0.0 ||
            elapsed >= duration) {

            workspaceReleaseTransition =
                WorkspaceReleaseTransition{};
        }
    }

    const auto releasingWorkspace =
        workspaceReleaseTransition.workspace.lock();

    const auto releaseIdentity =
        workspaceReleaseTransition.identity;

    double releaseProgress = 1.0;

    if (active && releasingWorkspace &&
        releaseIdentity != 0 &&
        config.workspaceLayoutAnimation->value()) {

        const double elapsed =
            std::chrono::duration<double, std::milli>(
                layoutNow - workspaceReleaseTransition.started
            ).count();

        releaseProgress = std::clamp(
            elapsed / workspaceReleaseTransition.duration,
            0.0, 1.0
        );
    }

    const bool releaseAnimating =
        active && releasingWorkspace &&
        releaseProgress < 1.0;

    const double releaseEased =
        1.0 - std::pow(1.0 - releaseProgress, 3.0);

    CBox releaseRenderBox = {0, 0, 0, 0};
    bool drawReleaseTile = false;

    const double exitDuration =
        config.workspaceExitDuration->value();

    const bool animateExit =
        active &&
        config.workspaceExitAnimation->value() &&
        std::isfinite(exitDuration) &&
        exitDuration > 0.0;

    if (!animateExit)
        exitTransitions.clear();

    const double enterDuration =
        config.workspaceEnterDuration->value();

    const bool animateEntry =
        active &&
        config.workspaceEnterAnimation->value() &&
        std::isfinite(enterDuration) &&
        enterDuration > 0.0;
    const double layoutDuration =
        config.workspaceLayoutDuration->value();

    const bool animateLayout =
        active &&
        config.workspaceLayoutAnimation->value() &&
        std::isfinite(layoutDuration) &&
        layoutDuration > 0.0;

    // Separate visual identity from mutable workspace IDs.
    for (auto& tile : workspaces) {
        tile.visualIdentity = tile.special
            ? -1
            : static_cast<int64_t>(tile.numbered);

        if (tile.special)
            continue;

        for (const auto& ref :
             State::workspaceState()->workspaces()) {
            const auto workspace = ref.lock();

            if (!workspace)
                continue;

            const auto id = workspace->numberedID();

            if (id && *id == tile.numbered) {
                tile.visualIdentity =
                    stableWorkspaceIdentity(workspace);
                break;
            }
        }
    }

    for (auto it = layoutTransitions.begin();
         it != layoutTransitions.end();) {
        const bool exists = std::any_of(
            workspaces.begin(), workspaces.end(),
            [&](const auto& tile) {
                return it->first == tile.visualIdentity;
            }
        );

        if (!exists) {
            const auto& previous = it->second;

            if (animateExit &&
                previous.visible &&
                previous.enterOpacity > 0.0 &&
                it->first != releaseIdentity) {

                exitTransitions.insert_or_assign(
                    it->first,
                    ExitTransition{
                        .tile = previous.tile,
                        .displayName = previous.displayName,
                        .position = previous.current,
                        .opacity = previous.enterOpacity,
                        .wasActive = previous.wasActive,
                        .started = layoutNow
                    }
                );
            }

            it = layoutTransitions.erase(it);
        } else {
            ++it;
        }
    }

    for (auto it = hoverTransitions.begin();
         it != hoverTransitions.end();) {

        const bool exists = std::any_of(
            workspaces.begin(),
            workspaces.end(),
            [&](const auto& tile) {
                const int64_t key = tile.visualIdentity;

                return key == it->first;
            }
        );

        if (!exists)
            it = hoverTransitions.erase(it);
        else
            ++it;
    }

    // Bound temporary exit state during rapid layout changes.
    constexpr size_t MAX_EXIT_TRANSITIONS = 32;

    while (exitTransitions.size() > MAX_EXIT_TRANSITIONS) {
        const auto oldest = std::min_element(
            exitTransitions.begin(),
            exitTransitions.end(),
            [](const auto& a, const auto& b) {
                return a.second.started < b.second.started;
            }
        );

        exitTransitions.erase(oldest);
    }

    // Removed tiles are visual only.
    // Never register input boxes or retain workspace references.
    for (auto it = exitTransitions.begin();
         animateExit && it != exitTransitions.end();) {

        const bool reappeared = std::any_of(
            workspaces.begin(), workspaces.end(),
            [&](const auto& tile) {
                return it->first == tile.visualIdentity;
            }
        );

        const auto& exiting = it->second;

        const double elapsed =
            std::chrono::duration<double, std::milli>(
                layoutNow - exiting.started
            ).count();

        const double t = std::clamp(
            elapsed / std::clamp(exitDuration, 1.0, 2000.0),
            0.0, 1.0
        );

        if (!animateExit || reappeared || t >= 1.0 ||
            it->first == releaseIdentity) {
            it = exitTransitions.erase(it);
            continue;
        }

        const SOverviewFadeGuard exitFadeGuard;

        g_overviewFade *= static_cast<float>(
            exiting.opacity * std::pow(1.0 - t, 3.0)
        );

        CBox exitBox = {
            exiting.position + scrollPosition,
            curWorkspaceRectOffsetY,
            workspaceBoxW,
            workspaceBoxH
        };

        renderRect(
            exitBox,
            workspaceBackgroundColor(exiting.wasActive, 0.0),
            workspaceRadius()
        );

        if (!config.hideBackgroundLayers->value()) {
            for (int layer = 0; layer < 2; ++layer) {
                for (auto& ref : owner->m_layerSurfaceLayers[layer]) {
                    const auto ls = ref.lock();

                    if (!ls)
                        continue;

                    CBox layerBox = {
                        exitBox.pos() +
                            (ls->position(
                                Desktop::View::IGeometric::GEOMETRIC_CURRENT
                            ) - owner->m_position) *
                            monitorSizeScaleFactor,
                        ls->size(
                            Desktop::View::IGeometric::GEOMETRIC_CURRENT
                        ) * monitorSizeScaleFactor
                    };

                    renderLayerStub(
                        ls, owner, layerBox, exitBox,
                        time, workspaceWallpaperOpacity()
                    );
                }
            }
        }

        const auto overlay =
            workspaceOverlayColor(exiting.wasActive, 0.0);

        if (overlay.a > 0)
            renderRect(exitBox, overlay, workspaceRadius());

        const auto borderColor = exiting.wasActive
            ? config.workspaceActiveBorder->value()
            : config.workspaceInactiveBorder->value();

        const int borderWidth =
            workspaceBorderWidth(exiting.wasActive);

        if (borderWidth > 0 &&
            CHyprColor(borderColor).a > 0) {
            renderBorder(
                exitBox,
                Config::CGradientValueData(borderColor),
                borderWidth
            );
        }

        renderWorkspaceLabel(
            exiting.tile, PHLWORKSPACE{},
            exitBox, monitorClip, owner->m_scale,
            exiting.wasActive, false,
            exiting.displayName
        );

        Hyprspace::RedrawScheduler::request(owner);

        ++it;
    }

    // Keep drag targeting independent from animated positions.
    const double slotStep =
        workspaceBoxW + workspaceGap() * owner->m_scale;

    const double firstSlotX = curWorkspaceRectOffsetX;

    for (size_t index = 0; index < workspaces.size(); ++index) {
        const auto& tile = workspaces[index];

        const auto ws = tile.special
            ? findDefaultSpecialWorkspace()
            : findNumberedWorkspace(tile.numbered);

        const bool activeTile = tile.special
            ? (ws && ws == owner->m_activeSpecialWorkspace)
            : (ws == owner->m_activeWorkspace);

        if (activeTile && !config.drawActiveWorkspace->value())
            continue;

        CBox referenceBox = {
            firstSlotX + index * slotStep,
            curWorkspaceRectOffsetY,
            workspaceBoxW,
            workspaceBoxH
        };

        referenceBox.scale(1 / owner->m_scale);
        referenceBox.x += owner->m_position.x;
        referenceBox.y += owner->m_position.y;

        workspaceDragReferenceBoxes.emplace_back(
            tile, referenceBox
        );
    }

    // Predict workspace order without mutating native state.
    std::map<int64_t, double> dragLayoutTargets;

    bool hideOutgoingWorkspace = false;

    if (workspaceDragInProgress &&
        workspaceDragOrigin &&
        workspaceDragCursorMonitor) {

        const auto sourceID =
            workspaceDragSource->numberedID();

        const auto destinationWidget =
            getWidgetForMonitor(workspaceDragCursorMonitor);

        if (sourceID && *sourceID >= 1 &&
            destinationWidget) {

            const auto destination =
                destinationWidget->workspaceDragDestination(
                    workspaceDragCursor
                );

            if (destination.anchor) {
                const auto anchorID =
                    destination.anchor->numberedID();

                if (anchorID && *anchorID >= 1 &&
                    destination.anchor->m_monitor.lock() ==
                        workspaceDragCursorMonitor) {

                    const bool sameMonitor =
                        workspaceDragOrigin ==
                        workspaceDragCursorMonitor;

                    const bool sameRange =
                        ((*sourceID - 1) / 1000) ==
                        ((*anchorID - 1) / 1000);

                    const bool validPrediction =
                        sameMonitor == sameRange;

                    if (validPrediction &&
                        (owner == workspaceDragOrigin ||
                         owner == workspaceDragCursorMonitor)) {

                        auto predicted = workspaces;

                        const SOverviewWorkspace moving{
                            .special = false,
                            .numbered = *sourceID,
                            .visualIdentity =
                                stableWorkspaceIdentity(
                                    workspaceDragSource
                                )
                        };

                        bool predictionReady = false;

                        if (owner == workspaceDragOrigin) {
                            const auto sourceIt = std::find_if(
                                predicted.begin(),
                                predicted.end(),
                                [&](const auto& tile) {
                                    return tile.visualIdentity ==
                                        moving.visualIdentity;
                                }
                            );

                            if (sourceIt != predicted.end()) {
                                predicted.erase(sourceIt);

                                if (!sameMonitor) {
                                    hideOutgoingWorkspace = true;
                                    predictionReady = true;
                                }
                            }
                        }

                        if (owner == workspaceDragCursorMonitor) {
                            auto anchorIt = std::find_if(
                                predicted.begin(),
                                predicted.end(),
                                [&](const auto& tile) {
                                    return !tile.special &&
                                        tile.numbered == *anchorID;
                                }
                            );

                            if (anchorIt != predicted.end()) {
                                if (destination.after)
                                    ++anchorIt;

                                predicted.insert(anchorIt, moving);
                                predictionReady = true;
                            }
                        }

                        if (predictionReady) {
                            const double count =
                                static_cast<double>(
                                    predicted.size()
                                );

                            const double predictedWidth =
                                workspaceBoxW * count +
                                workspaceGap() * owner->m_scale *
                                    std::max(0.0, count - 1.0);

                            const double predictedFirstX =
                                config.centerAligned->value()
                                    ? widgetBox.w / 2.0 -
                                        predictedWidth / 2.0
                                    : paddingX;

                            for (size_t index = 0;
                                 index < predicted.size();
                                 ++index) {

                                dragLayoutTargets.emplace(
                                    predicted[index].visualIdentity,
                                    predictedFirstX +
                                        index * slotStep
                                );
                            }
                        }
                    }
                }
            }
        }
    }

    for (const auto& tile : workspaces) {
        const auto ws = tile.special ? findDefaultSpecialWorkspace() : findNumberedWorkspace(tile.numbered);
        const bool activeTile = tile.special ? (ws && ws == owner->m_activeSpecialWorkspace) : (ws == owner->m_activeWorkspace);
        // Exclude scrolling from structural animation.
        const double naturalLayoutTarget =
            curWorkspaceRectOffsetX - scrollPosition;

        const int64_t layoutKey = tile.visualIdentity;

        const auto predictedTarget =
            dragLayoutTargets.find(layoutKey);

        const double layoutTarget =
            predictedTarget != dragLayoutTargets.end()
                ? predictedTarget->second
                : naturalLayoutTarget;

        auto [layoutIt, inserted] =
            layoutTransitions.try_emplace(layoutKey);

        auto& layout = layoutIt->second;

        layout.tile = tile;
        layout.displayName = ws
            ? ws->displayName()
            : std::string{};
        layout.wasActive = activeTile;
        layout.visible = true;

        if (inserted) {
            layout.enterOpacity =
                animateEntry && hadWorkspaceLayout
                    ? 0.0 : 1.0;

            layout.enterStarted = layoutNow;
        }

        if (!animateEntry ||
            layoutKey == releaseIdentity) {
            layout.enterOpacity = 1.0;
        } else if (layout.enterOpacity < 1.0) {
            const double elapsed =
                std::chrono::duration<double, std::milli>(
                    layoutNow - layout.enterStarted
                ).count();

            const double t = std::clamp(
                elapsed / std::clamp(
                    enterDuration, 1.0, 2000.0
                ),
                0.0, 1.0
            );

            layout.enterOpacity =
                1.0 - std::pow(1.0 - t, 3.0);

            if (layout.enterOpacity < 1.0) {
                Hyprspace::RedrawScheduler::request(owner);
            }
        }

        // Apply entry opacity only to this workspace.
        const SOverviewFadeGuard tileFadeGuard;

        g_overviewFade *= static_cast<float>(
            layout.enterOpacity
        );

        if (active && workspaceDragCaptured &&
            workspaceDragMoved && workspaceDragSource &&
            ws == workspaceDragSource) {

            const double opacity =
                config.workspaceDragSourceOpacity->value();

            g_overviewFade *= std::isfinite(opacity)
                ? visualOpacity(opacity)
                : 0.25F;
        }

        if (inserted || !animateLayout) {
            layout.from = layoutTarget;
            layout.current = layoutTarget;
            layout.target = layoutTarget;
            layout.started = layoutNow;
        } else if (
            std::abs(layout.current - layout.target) > 0.01 ||
            std::abs(layout.target - layoutTarget) > 0.01
        ) {
            const double elapsed =
                std::chrono::duration<double, std::milli>(
                    layoutNow - layout.started
                ).count();

            const double t = std::clamp(
                elapsed / std::clamp(
                    layoutDuration, 1.0, 2000.0
                ),
                0.0, 1.0
            );

            const double eased =
                1.0 - std::pow(1.0 - t, 3.0);

            layout.current = layout.from +
                (layout.target - layout.from) * eased;

            if (std::abs(layout.target - layoutTarget) > 0.01) {
                layout.from = layout.current;
                layout.target = layoutTarget;
                layout.started = layoutNow;
            }

            if (std::abs(layout.current - layout.target) > 0.01) {
                Hyprspace::RedrawScheduler::request(owner);
            } else {
                layout.current = layout.target;
            }
        }

        if (hideOutgoingWorkspace &&
            ws && ws == workspaceDragSource) {

            // The floating drag preview represents this tile.
            // Keep its transition state, but do not render it
            // or register interactive hitboxes at the origin.
            layout.visible = false;

            curWorkspaceRectOffsetX += slotStep;
            continue;
        }

        const double layoutCorrection =
            layout.current - naturalLayoutTarget;

        CBox curWorkspaceBox = {
            curWorkspaceRectOffsetX + layoutCorrection,
            curWorkspaceRectOffsetY,
            workspaceBoxW,
            workspaceBoxH
        };


        if (releaseAnimating &&
            ws && ws == releasingWorkspace &&
            ws->m_monitor.lock() == owner &&
            (!activeTile || config.drawActiveWorkspace->value())) {

            const auto startPosition =
                (workspaceReleaseTransition.position -
                    owner->m_position) * owner->m_scale;

            const auto startSize =
                workspaceReleaseTransition.size * owner->m_scale;

            releaseRenderBox = CBox{
                startPosition +
                    (curWorkspaceBox.pos() - startPosition) *
                        releaseEased,

                startSize +
                    (curWorkspaceBox.size() - startSize) *
                        releaseEased
            };

            drawReleaseTile = true;

            auto releaseHitBox = releaseRenderBox;
            releaseHitBox.scale(1 / owner->m_scale);
            releaseHitBox.x += owner->m_position.x;
            releaseHitBox.y += owner->m_position.y;

            workspaceBoxes.emplace_back(
                tile, releaseHitBox
            );

            curWorkspaceRectOffsetX += slotStep;

            Hyprspace::RedrawScheduler::request(owner);

            continue;
        }

        curWorkspaceRectOffsetX += layoutCorrection;

        Hyprutils::Utils::CScopeGuard restoreLayoutOffset(
            [&] {
                curWorkspaceRectOffsetX -= layoutCorrection;
            }
        );

        auto workspaceHoverBox = curWorkspaceBox;
        workspaceHoverBox.scale(1 / owner->m_scale);
        workspaceHoverBox.x += owner->m_position.x;
        workspaceHoverBox.y += owner->m_position.y;

        const auto hoverCursor =
            g_pInputManager->getMouseCoordsInternal();

        const bool hovered =
            active &&
            State::monitorState()->query().vec(
                hoverCursor
            ).run() == owner &&
            workspaceHoverBox.containsPoint(hoverCursor) &&
            (!activeTile || config.drawActiveWorkspace->value());

        const int hoverWidth = std::clamp<int>(
            config.workspaceHoverBorderSize->value(),
            0, 64
        );

        const int64_t hoverKey = tile.visualIdentity;

        auto& transition = hoverTransitions[hoverKey];
        const auto now = std::chrono::steady_clock::now();

        const double duration = config.workspaceHoverDuration->value();
        const double target = hovered ? 1.0 : 0.0;

        if (!config.workspaceHoverAnimation->value() ||
            !std::isfinite(duration) || duration <= 0.0) {
            transition.opacity = target;
        } else {
            const double elapsed =
                transition.last == std::chrono::steady_clock::time_point{}
                ? 0.0
                : std::clamp(
                    std::chrono::duration<double, std::milli>(
                        now - transition.last
                    ).count(), 0.0, 50.0
                );

            const double step = elapsed /
                std::clamp(duration, 1.0, 2000.0);

            transition.opacity = hovered
                ? std::min(1.0, transition.opacity + step)
                : std::max(0.0, transition.opacity - step);

            if (transition.opacity != target) {
                Hyprspace::RedrawScheduler::request(owner);
            }
        }

        transition.last = now;

        const double hoverProgress = transition.opacity;

        // workspace background rect (NOT background layer) and border
        if (activeTile) {
            if (!(hovered && hoverWidth > 0) && workspaceBorderWidth(true) >= 1 && CHyprColor(config.workspaceActiveBorder->value()).a > 0) {
                renderBorder(curWorkspaceBox, Config::CGradientValueData(config.workspaceActiveBorder->value()), workspaceBorderWidth(true));
            }
            if (!config.disableBlur->value()) {
                renderRectWithBlur(curWorkspaceBox, workspaceBackgroundColor(true, hoverProgress), workspaceRadius());
            }
            else {
                renderRect(curWorkspaceBox, workspaceBackgroundColor(true, hoverProgress), workspaceRadius());
            }
            if (!config.drawActiveWorkspace->value()) {
                layout.visible = false;
                curWorkspaceRectOffsetX += workspaceBoxW + (workspaceGap() * owner->m_scale);
                continue;
            }
        }
        else {
            if (!(hovered && hoverWidth > 0) && workspaceBorderWidth(false) >= 1 && CHyprColor(config.workspaceInactiveBorder->value()).a > 0) {
                renderBorder(curWorkspaceBox, Config::CGradientValueData(config.workspaceInactiveBorder->value()), workspaceBorderWidth(false));
            }
            if (!config.disableBlur->value()) {
                renderRectWithBlur(curWorkspaceBox, workspaceBackgroundColor(false, hoverProgress), workspaceRadius());
            }
            else {
                renderRect(curWorkspaceBox, workspaceBackgroundColor(false, hoverProgress), workspaceRadius());
            }
        }

        // background and bottom layers
        if (!config.hideBackgroundLayers->value()) {
            for (auto& ls : owner->m_layerSurfaceLayers[0]) {
                CBox layerBox = {curWorkspaceBox.pos() + (ls->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT) - owner->m_position) * monitorSizeScaleFactor, ls->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT) * monitorSizeScaleFactor};
                renderLayerStub(ls.lock(), owner, layerBox, curWorkspaceBox, time, workspaceWallpaperOpacity());
            }
            for (auto& ls : owner->m_layerSurfaceLayers[1]) {
                CBox layerBox = {curWorkspaceBox.pos() + (ls->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT) - owner->m_position) * monitorSizeScaleFactor, ls->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT) * monitorSizeScaleFactor};
                renderLayerStub(ls.lock(), owner, layerBox, curWorkspaceBox, time, workspaceWallpaperOpacity());
            }
        }

        // the mini panel to cover the awkward empty space reserved by the panel
        if (owner->m_activeWorkspace == ws && config.affectStrut->value()) {
            CBox miniPanelBox = {curWorkspaceRectOffsetX, curWorkspaceRectOffsetY, widgetBox.w * monitorSizeScaleFactor, widgetBox.h * monitorSizeScaleFactor};
            if (config.onBottom->value()) miniPanelBox = {curWorkspaceRectOffsetX, curWorkspaceRectOffsetY + workspaceBoxH - widgetBox.h * monitorSizeScaleFactor, widgetBox.w * monitorSizeScaleFactor, widgetBox.h * monitorSizeScaleFactor};

            if (!config.disableBlur->value()) {
                renderRectWithBlur(miniPanelBox, CHyprColor(0, 0, 0, 0));
            }
            else {
                // what
                renderRect(miniPanelBox, CHyprColor(0, 0, 0, 0));
            }

        }

        PHLWINDOW predictedWindow;
        PHLWINDOW predictedExisting;
        CBox predictedIncomingBox = {0};
        CBox predictedExistingBox = {0};

        if (active && !tile.special && ws &&
            ws->m_monitor.lock() == owner &&
            (hasPreviewDrag() || hasNativeDrag())) {

            const auto cursor =
                g_pInputManager->getMouseCoordsInternal();

            const auto delta = cursor - previewPressPosition;

            auto hoverBox = curWorkspaceBox;
            hoverBox.scale(1 / owner->m_scale);
            hoverBox.x += owner->m_position.x;
            hoverBox.y += owner->m_position.y;

            const auto dragged = hasNativeDrag()
                ? nativeDragWindow()
                : pressedPreviewWindow.lock();

            if (dragged && dragged->mapped() &&
                (dragged->m_workspace != ws || !dragged->isFloating() || hasNativeDrag()) &&
                (!dragged->isFloating() || hasNativeDrag()) &&
                (hasNativeDrag() ||
                 delta.x * delta.x + delta.y * delta.y > 36) &&
                hoverBox.containsPoint(cursor)) {

                const auto focalPoint =
                    owner->m_position +
                    Vector2D{
                        (cursor.x - hoverBox.x) /
                            hoverBox.w * owner->m_size.x,
                        (cursor.y - hoverBox.y) /
                            hoverBox.h * owner->m_size.y
                    };

                PHLWINDOW existing;
                int count = 0;
                double closestDistance = 1e30;

                for (const auto& candidate :
                     Desktop::windowState()->windows()) {

                    if (!candidate || !candidate->mapped() ||
                        candidate->m_workspace != ws)
                        continue;

                    if (candidate == dragged)
                        continue;

                    ++count;

                    if (!candidate->isFloating()) {
                        const auto pos = candidate->position(
                            Desktop::View::IGeometric::GEOMETRIC_CURRENT);
                        const auto size = candidate->size(
                            Desktop::View::IGeometric::GEOMETRIC_CURRENT);

                        const double dx = std::max({
                            pos.x - focalPoint.x,
                            0.0,
                            focalPoint.x - pos.x - size.x
                        });

                        const double dy = std::max({
                            pos.y - focalPoint.y,
                            0.0,
                            focalPoint.y - pos.y - size.y
                        });

                        const double distance = dx * dx + dy * dy;

                        if (distance < closestDistance) {
                            closestDistance = distance;
                            existing = candidate;
                        }
                    }
                }

                if (count == 0 || existing) {
                    auto area = ws->space()->workArea();

                    if (existing && count > 1) {
                        area = CBox{
                            existing->position(
                                Desktop::View::IGeometric::GEOMETRIC_CURRENT),
                            existing->size(
                                Desktop::View::IGeometric::GEOMETRIC_CURRENT)
                        };
                    }
                    const double scale =
                        monitorSizeScaleFactor * owner->m_scale;

                    CBox incoming = area;
                    CBox remaining = area;

                    if (existing) {
                        if (interactiveSplitHorizontal(area, focalPoint)) {
                            incoming.w = area.w / 2.0;
                            remaining.w = area.w - incoming.w;
                            if (focalPoint.x < area.x + area.w / 2.0)
                                remaining.x += incoming.w;
                            else
                                incoming.x += remaining.w;
                        } else {
                            incoming.h = area.h / 2.0;
                            remaining.h = area.h - incoming.h;
                            if (focalPoint.y < area.y + area.h / 2.0)
                                remaining.y += incoming.h;
                            else
                                incoming.y += remaining.h;
                        }
                    }

                    auto miniature = [&](const CBox& box) {
                        const double inset = 4.0 * scale;
                        return CBox{
                            curWorkspaceBox.pos() +
                                (box.pos() - owner->m_position) *
                                scale + Vector2D{inset, inset},
                            box.size() * scale -
                                Vector2D{2 * inset, 2 * inset}
                        };
                    };

                    predictedIncomingBox = miniature(incoming);
                    predictedExistingBox = miniature(remaining);

                    if (predictedIncomingBox.w > 0 &&
                        predictedIncomingBox.h > 0) {
                        predictedWindow = dragged;
                        predictedExisting = existing;
                    }
                }
            }
        }

        if (ws != nullptr) {
            // draw tiled windows
            for (auto& w : Desktop::windowState()->windows()) {
                if (!w) continue;
                if (w->m_workspace == ws && !w->isFloating()) {
                    double wX = curWorkspaceRectOffsetX + ((w->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT).x - owner->m_position.x) * monitorSizeScaleFactor * owner->m_scale);
                    double wY = curWorkspaceRectOffsetY + ((w->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT).y - owner->m_position.y) * monitorSizeScaleFactor * owner->m_scale);
                    double wW = w->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT).x * monitorSizeScaleFactor * owner->m_scale;
                    double wH = w->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT).y * monitorSizeScaleFactor * owner->m_scale;
                    if (!(wW > 0 && wH > 0)) continue;
                    CBox curWindowBox = {wX, wY, wW, wH};
                    //g_pHyprOpenGL->renderRectWithBlur(&curWindowBox, CHyprColor(0, 0, 0, 0));
                    if (predictedExisting &&
                        w == predictedExisting) {
                        if (!renderDraggedSurfaces(
                                ctx, owner, w, predictedExistingBox,
                                curWorkspaceBox, workspaceWindowOpacity(), true))
                            renderWindowStub(w, owner,
                                owner->m_activeWorkspace,
                                curWindowBox, curWorkspaceBox, time);
                    } else {
                        renderWindowStub(w, owner,
                            owner->m_activeWorkspace,
                            curWindowBox, curWorkspaceBox, time);
                    }

                    if (w->mapped()) {
                        auto hitBox = curWindowBox;
                        auto clipBox = curWorkspaceBox;

                        hitBox.scale(1 / owner->m_scale);
                        clipBox.scale(1 / owner->m_scale);

                        hitBox.x += owner->m_position.x;
                        hitBox.y += owner->m_position.y;
                        clipBox.x += owner->m_position.x;
                        clipBox.y += owner->m_position.y;

                        windowBoxes.emplace_back(
                            w, hitBox, clipBox
                        );
                    }
                }
            }
            // draw floating windows
            for (auto& w : Desktop::windowState()->windows()) {
                if (!w) continue;
                if (w->m_workspace == ws && w->isFloating() && ws->getLastFocusedWindow() != w) {
                    double wX = curWorkspaceRectOffsetX + ((w->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT).x - owner->m_position.x) * monitorSizeScaleFactor * owner->m_scale);
                    double wY = curWorkspaceRectOffsetY + ((w->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT).y - owner->m_position.y) * monitorSizeScaleFactor * owner->m_scale);
                    double wW = w->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT).x * monitorSizeScaleFactor * owner->m_scale;
                    double wH = w->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT).y * monitorSizeScaleFactor * owner->m_scale;
                    if (!(wW > 0 && wH > 0)) continue;
                    CBox curWindowBox = {wX, wY, wW, wH};
                    //g_pHyprOpenGL->renderRectWithBlur(&curWindowBox, CHyprColor(0, 0, 0, 0));
                    renderWindowStub(w, owner, owner->m_activeWorkspace, curWindowBox, curWorkspaceBox, time);

                    if (w->mapped()) {
                        auto hitBox = curWindowBox;
                        auto clipBox = curWorkspaceBox;

                        hitBox.scale(1 / owner->m_scale);
                        clipBox.scale(1 / owner->m_scale);

                        hitBox.x += owner->m_position.x;
                        hitBox.y += owner->m_position.y;
                        clipBox.x += owner->m_position.x;
                        clipBox.y += owner->m_position.y;

                        windowBoxes.emplace_back(
                            w, hitBox, clipBox
                        );
                    }
                }
            }
            // draw last focused floating window on top
            if (ws->getLastFocusedWindow())
                if (ws->getLastFocusedWindow()->isFloating()) {
                    const auto w = ws->getLastFocusedWindow();
                    double wX = curWorkspaceRectOffsetX + ((w->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT).x - owner->m_position.x) * monitorSizeScaleFactor * owner->m_scale);
                    double wY = curWorkspaceRectOffsetY + ((w->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT).y - owner->m_position.y) * monitorSizeScaleFactor * owner->m_scale);
                    double wW = w->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT).x * monitorSizeScaleFactor * owner->m_scale;
                    double wH = w->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT).y * monitorSizeScaleFactor * owner->m_scale;
                    if (!(wW > 0 && wH > 0)) continue;
                    CBox curWindowBox = {wX, wY, wW, wH};
                    //g_pHyprOpenGL->renderRectWithBlur(&curWindowBox, CHyprColor(0, 0, 0, 0));
                    renderWindowStub(w, owner, owner->m_activeWorkspace, curWindowBox, curWorkspaceBox, time);

                    if (w->mapped()) {
                        auto hitBox = curWindowBox;
                        auto clipBox = curWorkspaceBox;

                        hitBox.scale(1 / owner->m_scale);
                        clipBox.scale(1 / owner->m_scale);

                        hitBox.x += owner->m_position.x;
                        hitBox.y += owner->m_position.y;
                        clipBox.x += owner->m_position.x;
                        clipBox.y += owner->m_position.y;

                        windowBoxes.emplace_back(
                            w, hitBox, clipBox
                        );
                    }
                }
        }

        if (owner->m_activeWorkspace != ws || !config.hideRealLayers->value()) {
            // this layer is hidden for real workspace when panel is displayed
            if (!config.hideTopLayers->value())
                for (auto& ls : owner->m_layerSurfaceLayers[2]) {
                    CBox layerBox = {curWorkspaceBox.pos() + (ls->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT) - owner->m_position) * monitorSizeScaleFactor, ls->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT) * monitorSizeScaleFactor};
                    renderLayerStub(ls.lock(), owner, layerBox, curWorkspaceBox, time);
                }

            if (!config.hideOverlayLayers->value())
                for (auto& ls : owner->m_layerSurfaceLayers[3]) {
                    CBox layerBox = {curWorkspaceBox.pos() + (ls->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT) - owner->m_position) * monitorSizeScaleFactor, ls->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT) * monitorSizeScaleFactor};
                    renderLayerStub(ls.lock(), owner, layerBox, curWorkspaceBox, time);
                }
        }


        // Optional visual overlay above workspace
        // contents, below drag previews and labels.
        const auto overlayColor =
            workspaceOverlayColor(activeTile, hoverProgress);

        if (overlayColor.a > 0) {
            renderRect(
                curWorkspaceBox,
                overlayColor,
                workspaceRadius()
            );
        }

        // Resets workspaceBox to scaled absolute coordinates for input detection.
        // While rendering is done in pixel coordinates, input detection is done in
        // scaled coordinates, taking into account monitor scaling.
        // Since the monitor position is already given in scaled coordinates,
        // we only have to scale all relative coordinates, then add them to the
        // monitor position to get a scaled absolute position.
        if (active && (hasPreviewDrag() || hasNativeDrag())) {
                const auto cursor =
                    g_pInputManager->getMouseCoordsInternal();

            const auto delta = cursor - previewPressPosition;

            auto hoverBox = curWorkspaceBox;
            hoverBox.scale(1 / owner->m_scale);
            hoverBox.x += owner->m_position.x;
            hoverBox.y += owner->m_position.y;

            if ((hasNativeDrag() ||
                 delta.x * delta.x + delta.y * delta.y > 36) &&
                hoverBox.containsPoint(cursor)) {

                // Visual destination preview only.
                // Never move windows or create workspaces here.
                const auto dragged = hasNativeDrag()
                    ? nativeDragWindow()
                    : pressedPreviewWindow.lock();

                if (!tile.special && ws && dragged &&
                    dragged->mapped() &&
                    ws->m_monitor.lock() == owner &&
                    (dragged->m_workspace != ws || !dragged->isFloating() || hasNativeDrag())) {

                    const auto size = dragged->size(
                        Desktop::View::IGeometric::GEOMETRIC_CURRENT
                    );

                    if (predictedWindow &&
                        predictedWindow == dragged) {
                        if (dragDestinationOpacity() > 0.F &&
                            renderDraggedSurfaces(
                                ctx, owner, dragged,
                                predictedIncomingBox,
                                curWorkspaceBox,
                                dragDestinationOpacity(), true)) {
                            g_destinationPreviewVisible = true;

                            renderBorder(
                                predictedIncomingBox,
                                Config::CGradientValueData(
                                    config.workspaceActiveBorder->value()),
                                2);
                        }
                    } else if (size.x > 0 && size.y > 0) {
                        const double padding =
                            8.0 * owner->m_scale;

                        const double availableW =
                            curWorkspaceBox.w - 2.0 * padding;

                        const double availableH =
                            curWorkspaceBox.h - 2.0 * padding;

                        if (availableW > 0 && availableH > 0) {
                            const double scale = std::min({
                                monitorSizeScaleFactor *
                                    owner->m_scale,
                                availableW / size.x,
                                availableH / size.y
                            });

                            const auto ghostSize = size * scale;

                            CBox ghostBox = {
                                curWorkspaceBox.pos() +
                                    (curWorkspaceBox.size() -
                                     ghostSize) / 2.0,
                                ghostSize
                            };

                            if (dragGhostOpacity() > 0.F &&
                                renderDraggedSurfaces(
                                    ctx, owner,
                                    dragged,
                                    ghostBox,
                                    curWorkspaceBox,
                                    dragGhostOpacity(),
                                    true
                                )) {
                                renderBorder(
                                    ghostBox,
                                    Config::CGradientValueData(
                                        config.workspaceActiveBorder->value()
                                    ),
                                    2
                                );
                            }
                        }
                    }
                }

            }
        }




        CHyprColor hoverColor =
            config.workspaceHoverBorder->value();

        hoverColor.a *= hoverProgress;

        if (hoverWidth > 0 && hoverColor.a > 0) {
            renderBorder(
                curWorkspaceBox,
                Config::CGradientValueData(hoverColor),
                hoverWidth
            );
        }

        renderWorkspaceLabel(
            tile, ws, curWorkspaceBox, monitorClip,
            owner->m_scale, activeTile, hovered
        );

        curWorkspaceBox.scale(1 / owner->m_scale);

        curWorkspaceBox.x += owner->m_position.x;
        curWorkspaceBox.y += owner->m_position.y;
        workspaceBoxes.emplace_back(std::make_tuple(tile, curWorkspaceBox));

        // set the current position to the next workspace box
        curWorkspaceRectOffsetX += workspaceBoxW + workspaceGap() * owner->m_scale;
    }

    // Workspace drag destination is independent of window drops.
    if (active &&
        workspaceDragCaptured &&
        workspaceDragMoved &&
        workspaceDragSource &&
        config.workspaceDragIndicator->value()) {

        const auto cursor =
            g_pInputManager->getMouseCoordsInternal();

        if (State::monitorState()->query().vec(cursor).run() == owner) {
            const auto destination =
                workspaceDragDestination(cursor);

            if (destination.anchor) {
                CBox indicator = destination.indicator;

                indicator.x -= owner->m_position.x;
                indicator.y -= owner->m_position.y;
                indicator.scale(owner->m_scale);

                overviewContext().m_data.clipBox = monitorClip;

                CHyprColor color =
                    config.workspaceHoverBorder->value();

                if (color.a <= 0)
                    color = config.workspaceActiveBorder->value();

                renderRect(
                    indicator,
                    color,
                    indicator.w / 2.0
                );
            }
        }
    }

    // Build workspace insertion zones.
    if (active && (hasPreviewDrag() || hasNativeDrag())) {
        const auto cursor =
            g_pInputManager->getMouseCoordsInternal();

        const auto delta = cursor - previewPressPosition;

        if (hasNativeDrag() ||
            delta.x * delta.x + delta.y * delta.y > 36) {
            const double margin = workspaceGap();

            for (size_t i = 0; i < workspaceBoxes.size(); ++i) {
                const auto& [tile, box] = workspaceBoxes[i];

                if (tile.special)
                    continue;

                double left = box.x - margin;

                if (i > 0) {
                    const auto& previousBox =
                        std::get<1>(workspaceBoxes[i - 1]);

                    left = previousBox.x + previousBox.w;
                }

                const double width = box.x - left;

                if (width <= 0)
                    continue;

                CBox zone = {
                    left,
                    box.y,
                    width,
                    box.h
                };

                insertionBoxes.emplace_back(
                    tile.numbered, zone
                );

                if (zone.containsPoint(cursor)) {
                    CBox indicator = {
                        zone.x + zone.w / 2. - 2.,
                        zone.y,
                        4.,
                        zone.h
                    };

                    indicator.x -= owner->m_position.x;
                    indicator.y -= owner->m_position.y;
                    indicator.scale(owner->m_scale);

                    renderRect(
                        indicator,
                        config.workspaceActiveBorder->value()
                    );
                }
            }
        }
    }

    overviewContext().m_data.clipBox = monitorClip;

    if (drawReleaseTile &&
        releasingWorkspace &&
        releaseRenderBox.w > 0 &&
        releaseRenderBox.h > 0) {

        const SOverviewFadeGuard releaseFadeGuard;

        const double opacity =
            workspaceReleaseTransition.opacity +
            (1.0 - workspaceReleaseTransition.opacity) *
                releaseEased;

        g_overviewFade *= visualOpacity(opacity);

        renderWorkspaceDragTile(
            ctx, releasingWorkspace,
            owner, owner,
            releaseRenderBox, monitorClip, time
        );
    }

    if (active && workspaceDragCaptured &&
        workspaceDragMoved && workspaceDragSource &&
        workspaceDragSize.x > 0 && workspaceDragSize.y > 0) {

        const auto cursor =
            g_pInputManager->getMouseCoordsInternal();

        const auto source = workspaceDragSource->m_monitor.lock();

        if (source &&
            State::monitorState()->query().vec(cursor).run() == owner) {

            const double configuredScale =
                config.workspaceDragScale->value();

            const double scale = std::isfinite(configuredScale)
                ? std::clamp(configuredScale, 0.25, 2.0)
                : 1.0;

            const double configuredOpacity =
                config.workspaceDragOpacity->value();

            const float opacity = std::isfinite(configuredOpacity)
                ? visualOpacity(configuredOpacity)
                : 0.95F;

            const CBox dragBox = {
                (cursor - workspaceDragGrabOffset * scale -
                    owner->m_position) * owner->m_scale,
                workspaceDragSize * scale * owner->m_scale
            };

            if (opacity > 0.F) {
                const SOverviewFadeGuard dragFadeGuard;
                g_overviewFade *= opacity;

                renderWorkspaceDragTile(
                    ctx, workspaceDragSource,
                    source, owner, dragBox, monitorClip, time
                );
            }
        }
    }

    if (active) {
        const auto preview = pressedPreviewWindow.lock();
        const auto cursor =
            g_pInputManager->getMouseCoordsInternal();

        const auto delta = cursor - previewPressPosition;

        if (preview && preview->mapped() &&
            delta.x * delta.x + delta.y * delta.y > 36) {

            const double scale =
                dragPreviewScaleMultiplier();

            const auto pos =
                (cursor - previewGrabOffset * scale -
                 owner->m_position) * owner->m_scale;

            CBox dragBox = {
                pos,
                previewSize * scale * owner->m_scale
            };

            const float opacity =
                dragPreviewOpacity(
                    g_destinationPreviewVisible
                );

            if (opacity * dragCursorOpacity() > 0.005F) {
                renderDraggedSurfaces(
                    ctx, owner, preview, dragBox, monitorClip,
                    dragCursorOpacity() * opacity
                );
            }
        }
    }
}


void CHyprspaceWidget::applyInteractiveDrop(
    PHLWINDOW window,
    PHLWORKSPACE workspace,
    Vector2D coords
) {
    const auto owner = getOwner();

    if (!owner || !window || !workspace ||
        !window->mapped() || window->isFloating() ||
        window->m_workspace != workspace ||
        workspace->m_monitor.lock() != owner)
        return;

    PHLWINDOW other;
    int tiledCount = 0;

    for (const auto& candidate :
         Desktop::windowState()->windows()) {

        if (!candidate || !candidate->mapped() ||
            candidate->m_workspace != workspace ||
            candidate->isFloating())
            continue;

        ++tiledCount;

        if (candidate != window)
            other = candidate;
    }

    if (tiledCount < 2 || !other)
        return;

    const auto space = workspace->space();

    if (!space || !space->algorithm())
        return;

    const auto area = space->workArea();

    for (const auto& [tile, box] : workspaceBoxes) {
        if (tile.special ||
            findNumberedWorkspace(tile.numbered) != workspace ||
            !box.containsPoint(coords) ||
            box.w <= 0 || box.h <= 0)
            continue;

        const auto focalPoint =
            owner->m_position + Vector2D{
                (coords.x - box.x) / box.w * owner->m_size.x,
                (coords.y - box.y) / box.h * owner->m_size.y
            };

        auto* dwindle =
            dynamic_cast<Layout::Tiled::CDwindleAlgorithm*>(
                space->algorithm()->tiledAlgo().get()
            );

        if (!dwindle)
            return;

        if (tiledCount > 2) {
            const auto target = window->layoutTarget();

            if (!target || !dwindle->getNodeFromWindow(window))
                return;

            PHLWINDOW selected;
            double closestDistance = 1e30;
            CBox selectedBox = {0};

            for (const auto& candidate :
                 Desktop::windowState()->windows()) {

                if (!candidate || candidate == window ||
                    !candidate->mapped() ||
                    candidate->isFloating() ||
                    candidate->m_workspace != workspace)
                    continue;

                const auto candidateNode =
                    dwindle->getNodeFromWindow(candidate);

                if (!candidateNode)
                    continue;

                const auto rect = candidateNode->box;

                const double dx = std::max({
                    rect.x - focalPoint.x,
                    0.0,
                    focalPoint.x - rect.x - rect.w
                });

                const double dy = std::max({
                    rect.y - focalPoint.y,
                    0.0,
                    focalPoint.y - rect.y - rect.h
                });

                const double distance = dx * dx + dy * dy;

                if (distance < closestDistance) {
                    closestDistance = distance;
                    selected = candidate;
                    selectedBox = rect;
                }
            }

            if (!selected ||
                selectedBox.w <= 0 || selectedBox.h <= 0)
                return;

            const bool horizontal =
                interactiveSplitHorizontal(
                    selectedBox, focalPoint
                );

            const bool first = horizontal
                ? focalPoint.x <
                    selectedBox.x + selectedBox.w / 2.0
                : focalPoint.y <
                    selectedBox.y + selectedBox.h / 2.0;

            const char* direction = horizontal
                ? (first ? "preselect l" : "preselect r")
                : (first ? "preselect u" : "preselect d");

            const auto algorithm = space->algorithm();

            algorithm->removeTarget(target);

            const auto destinationNode =
                dwindle->getNodeFromWindow(selected);

            if (!destinationNode) {
                algorithm->moveTarget(target, focalPoint);
                return;
            }

            const auto destinationPoint =
                destinationNode->box.middle();

            const auto selection =
                dwindle->layoutMsg(direction);

            algorithm->moveTarget(
                target, destinationPoint, false
            );

            if (selection.has_value()) {
                const auto reset =
                    dwindle->layoutMsg("preselect reset");

                if (!reset.has_value())
                    return;
            }

            return;
        }

        const auto node = dwindle->getNodeFromWindow(window);
        const auto otherNode = dwindle->getNodeFromWindow(other);

        if (!node || !otherNode)
            return;

        const auto parent = node->pParent.lock();

        if (!parent || otherNode->pParent.lock() != parent)
            return;

        const bool horizontal =
            interactiveSplitHorizontal(area, focalPoint);

        if (parent->splitTop != !horizontal) {
            parent->splitTop = !horizontal;

            parent->recalcSizePosRecursive(
                true, horizontal, !horizontal
            );
        }

        const auto windowCenter =
            window->position(
                Desktop::View::IGeometric::GEOMETRIC_GOAL) +
            window->size(
                Desktop::View::IGeometric::GEOMETRIC_GOAL) / 2.0;

        const auto otherCenter =
            other->position(
                Desktop::View::IGeometric::GEOMETRIC_GOAL) +
            other->size(
                Desktop::View::IGeometric::GEOMETRIC_GOAL) / 2.0;

        const auto delta = windowCenter - otherCenter;

        // Do not swap when the actual split axis differs.
        if (horizontal != (std::abs(delta.x) > std::abs(delta.y)))
            return;

        const bool wantedFirst = horizontal
            ? focalPoint.x < area.x + area.w / 2.0
            : focalPoint.y < area.y + area.h / 2.0;

        const bool actualFirst = horizontal
            ? windowCenter.x < otherCenter.x
            : windowCenter.y < otherCenter.y;

        if (wantedFirst != actualFirst &&
            window->layoutTarget() &&
            other->layoutTarget()) {

            space->algorithm()->swapTargets(
                window->layoutTarget(),
                other->layoutTarget()
            );
        }

        return;
    }
}
