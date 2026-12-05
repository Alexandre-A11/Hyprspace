#include <string>
#include <memory>
#pragma once
#include <chrono>
#include <map>
#include <hyprland/src/Compositor.hpp>
#include <hyprland/src/managers/fullscreen/FullscreenController.hpp>
#include <hyprland/src/workspace/AbstractWorkspace.hpp>
#include <hyprutils/animation/AnimationConfig.hpp>

namespace Render {
    class CRenderContext;
}

// One tile in the overview strip. Numbered workspaces use `numbered` (from 1).
// 0.57 special workspaces are a type, not a negative id.
struct SOverviewWorkspace {
    bool                            special  = false;
    Workspace::WorkspaceIDContainer numbered = 0;
    int64_t visualIdentity = 0;
};

class CHyprspaceWidget {

    bool active = false;

    struct WorkspaceIdentityRecord {
        PHLWORKSPACEREF workspace;
        int64_t identity;
    };

    inline static std::vector<WorkspaceIdentityRecord>
        workspaceIdentities;

    inline static int64_t nextWorkspaceIdentity = -2;

    static int64_t stableWorkspaceIdentity(
        const PHLWORKSPACE& workspace
    ) {
        int64_t existingIdentity = 0;

        for (auto it = workspaceIdentities.begin();
             it != workspaceIdentities.end();) {
            const auto existing = it->workspace.lock();

            if (!existing) {
                it = workspaceIdentities.erase(it);
                continue;
            }

            if (existing == workspace)
                existingIdentity = it->identity;

            ++it;
        }

        if (existingIdentity != 0)
            return existingIdentity;

        const auto identity = nextWorkspaceIdentity--;

        workspaceIdentities.push_back({
            workspace, identity
        });

        return identity;
    }

    struct HoverTransition {
        double opacity = 0.0;
        std::chrono::steady_clock::time_point last{};
    };

    std::map<int64_t, HoverTransition> hoverTransitions;

    struct LayoutTransition {
        SOverviewWorkspace tile{};
        std::string displayName{};
        bool wasActive = false;
        bool visible = false;
        double enterOpacity = 1.0;
        std::chrono::steady_clock::time_point enterStarted{};
        double from = 0.0;
        double current = 0.0;
        double target = 0.0;
        std::chrono::steady_clock::time_point started{};
    };

    std::map<int64_t, LayoutTransition> layoutTransitions;

    struct ExitTransition {
        SOverviewWorkspace tile{};
        std::string displayName{};
        double position = 0.0;
        double opacity = 1.0;
        bool wasActive = false;
        std::chrono::steady_clock::time_point started{};
    };

    std::map<int64_t, ExitTransition> exitTransitions;

    int64_t ownerID;

    // animation override stuff
    SP<Hyprutils::Animation::SAnimationPropertyConfig> curAnimationConfig;
    SP<Hyprutils::Animation::SAnimationPropertyConfig>
        scrollAnimationConfig;

    void updatePanelAnimationSpeed(bool opening);


    // for checking mouse hover for workspace drag and move
    // modified on draw call, accessed on mouse click and release
    std::vector<std::tuple<SOverviewWorkspace, CBox>> workspaceBoxes;

    // Unanimated slots used exclusively for workspace drag targeting.
    std::vector<std::tuple<SOverviewWorkspace, CBox>>
        workspaceDragReferenceBoxes;


    // Workspace insertion zones in global logical coordinates
    std::vector<std::tuple<
        Workspace::WorkspaceIDContainer, CBox
    >> insertionBoxes;

    // Miniature window hitboxes
    std::vector<std::tuple<PHLWINDOWREF, CBox, CBox>> windowBoxes;
    // Shared drag state across all monitor overviews
    inline static PHLWORKSPACE workspaceDragSource{};
    inline static Vector2D workspaceDragPressPosition{};
    inline static bool workspaceDragCaptured = false;
    inline static bool workspaceDragMoved = false;
    inline static Vector2D workspaceDragGrabOffset{};
    inline static Vector2D workspaceDragSize{};

    struct WorkspaceReleaseTransition {
        PHLWORKSPACEREF workspace{};
        int64_t identity = 0;
        Vector2D position{};
        Vector2D size{};
        double opacity = 1.0;
        double duration = 200.0;
        std::chrono::steady_clock::time_point started{};
    };

    static WorkspaceReleaseTransition
        workspaceReleaseTransition;

    inline static PHLWINDOWREF pressedPreviewWindow{};
    inline static Vector2D previewPressPosition{};
    inline static Vector2D previewSize{};
    inline static Vector2D previewGrabOffset{};

    // for storing the fullscreen state of windows prior to overview activation (which unfullscreens all windows)
    std::vector<std::tuple<PHLWINDOWREF, Fullscreen::eFullscreenMode>> prevFullscreen;

    // for storing the layer alpha values prior to overview activation (which sets all panel to transparent when configured)
    std::vector<std::tuple<PHLLS, float>> oLayerAlpha;

    // for click-to-exit
    std::chrono::system_clock::time_point lastPressedTime = std::chrono::high_resolution_clock::now();

    bool swiping = false;
    // whether if the panel is active before the current swiping event
    bool activeBeforeSwipe = false;
    double avgSwipeSpeed = 0.;
    // number of swiping speed frames recorded
    int swipePoints = 0;
    // on second thought, this seems redundant as we could just write to curYOffset while swiping
    double curSwipeOffset = 10.;

    PHLANIMVAR<float> workspaceScrollOffset;

    double scrollMinimum = 0.0;
    double scrollMaximum = 0.0;

    std::chrono::steady_clock::time_point
        autoScrollLastFrame{};

    void updateAutoScroll();
    void resetAutoScroll();

    bool containsScrollPanel(Vector2D coords);
    void scrollBy(double delta, bool immediate = false);

public:

    // for slide-in animation and swiping
    PHLANIMVAR<float> curYOffset;

    CHyprspaceWidget(uint64_t);
    ~CHyprspaceWidget();

    PHLMONITOR getOwner();
    bool isActive();

    void show();
    void hide();

    void updateConfig();

    // should be called active or not
    void draw(Render::CRenderContext& ctx);

    // reserves area on owner monitor
    void updateLayout();

    static bool hasPreviewDrag() {
        return static_cast<bool>(pressedPreviewWindow.lock());
    }

    static void cancelPreviewDrag() {
        pressedPreviewWindow = {};
    }

    static bool hasNativeDrag();
    static PHLWINDOW nativeDragWindow();

    static void initNativeDragAnimation();
    static void updateNativeDragConfig();
    static void resetNativeDragAnimation();
    static void destroyNativeDragAnimation();
    static void clearWorkspaceLabelCache();
    static bool updateNativeDragAnimation(float target);
    float nativeDragTargetScale();


    bool containsNativeDragPanel(Vector2D coords);

    bool drawScaledNativeDrag(
        Render::CRenderContext& ctx,
        PHLWINDOW window
    );

    PHLWORKSPACE nativeDropWorkspace(Vector2D coords);

    void applyInteractiveDrop(
        PHLWINDOW window,
        PHLWORKSPACE workspace,
        Vector2D coords
    );

    PHLWORKSPACE nativeInsertionAnchor(Vector2D coords);

    PHLWORKSPACE insertNativeWorkspace(PHLWORKSPACE anchor);
    struct WorkspaceDragDestination {
        PHLWORKSPACE anchor{};
        bool after = false;
        CBox indicator{};
    };

    WorkspaceDragDestination workspaceDragDestination(
        Vector2D coords
    );

    bool reorderWorkspace(
        PHLWORKSPACE source,
        PHLWORKSPACE anchor,
        bool after
    );

    bool transferWorkspace(
        PHLWORKSPACE source,
        PHLWORKSPACE anchor,
        bool after
    );

    bool beginWorkspaceDrag(Vector2D coords);
    static void updateWorkspaceDrag(Vector2D coords);
    static void cancelWorkspaceDrag();
    static bool finishWorkspaceDrag(Vector2D coords);

    static bool hasWorkspaceDragCapture() {
        return workspaceDragCaptured;
    }

    bool buttonEvent(bool, Vector2D coords);
    bool axisEvent(double, wl_pointer_axis axis, Vector2D coords);

    bool isSwiping();

    bool beginSwipe(IPointer::SSwipeBeginEvent);
    bool updateSwipe(IPointer::SSwipeUpdateEvent);
    bool endSwipe(IPointer::SSwipeEndEvent);

};

// Retrieve the overview widget associated with a monitor.
std::shared_ptr<CHyprspaceWidget> getWidgetForMonitor(
    PHLMONITORREF pMonitor
);
