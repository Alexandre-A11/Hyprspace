import QtQuick
import QtQuick.Controls
import QtTest
import Horizon
import "../../qml/Strings.js" as Strings

Item {
    id: host
    width: 1180
    height: 820

    Component {
        id: studioComponent
        StudioPage { anchors.fill: parent }
    }

    Component {
        id: mainComponent
        Main {}
    }

    TestCase {
        id: tc
        name: "Studio"
        when: windowShown

        property var studio: null

        function init() {
            // A window closed by an earlier test takes the focus with it; shortcuts need it.
            host.Window.window.requestActivate()
            tryCompare(host.Window.window, "active", true)
            fakeSetup.reset()
            studio = createTemporaryObject(studioComponent, host, { controller: fakeSetup.controller, pt: false, monitor: Qt.size(1920, 1080) })
            verify(studio)
            fakeSetup.controller.refresh()
            tryCompare(fakeSetup.controller, "loaded", true, 5000)
            tryCompare(fakeSetup.controller, "busy", false, 5000)
        }

        function show(key) {
            findChild(studio, "search").text = key
            wait(0)
            let field = findChild(studio, "number:" + key)
            if (!field || !field.visible)
                field = findChild(studio, "switch:" + key)
            verify(field && field.visible, "visible control for " + key)
            return field
        }

        function typeInto(field, text) {
            field.forceActiveFocus()
            field.selectAll()
            keyClick(Qt.Key_Delete)
            for (const ch of text)
                keyClick(ch)
            keyClick(Qt.Key_Return)
            wait(0)
        }

        function click(name) {
            const button = findChild(studio, name)
            tryCompare(button, "visible", true)
            verify(button.enabled, name + " is enabled")
            wait(20) // let the footer settle
            mouseClick(button)
            wait(0)
        }

        // The path a person follows: review the draft, then apply it.
        function applyDraft() {
            if (!studio.reviewing)
                click("review")
            verify(studio.reviewing)
            click("apply")
            waitIdle()
        }

        function waitIdle() {
            tryCompare(fakeSetup.controller, "busy", false, 5000)
        }

        // Regression: the expanded writer turned "0.5" into "5" while typing.
        function test_decimalTypingKeepsDecimalPoint() {
            const field = show("panelOpacity")
            field.forceActiveFocus()
            field.selectAll()
            keyClick(Qt.Key_Delete)
            keyClick("0"); keyClick("."); keyClick("5")
            compare(field.text, "0.5")          // nothing rewritten mid-typing
            compare(studio.draft.panelOpacity, undefined)
            keyClick(Qt.Key_Return)
            compare(studio.draft.panelOpacity, 0.005) // shown as a percentage
        }

        function test_commaDecimalSeparator() {
            typeInto(show("workspaceDragOpacity"), "25,5")
            compare(studio.draft.workspaceDragOpacity, 0.255)
        }

        function test_invalidTextIsRejectedWithMessage() {
            const field = show("panelOpacity")
            typeInto(field, "abc")
            compare(studio.draft.panelOpacity, undefined)
            verify(findChild(studio, "note:panelOpacity").text.length > 0)
        }

        function test_outOfRangeIsRejected() {
            typeInto(show("panelOpacity"), "500")
            compare(studio.draft.panelOpacity, undefined)
            compare(findChild(studio, "note:panelOpacity").text, "Value outside the allowed range")
            verify(findChild(studio, "noteIcon:panelOpacity").visible) // not by color alone
            typeInto(show("panelOpacity"), "40")
            compare(studio.draft.panelOpacity, 0.4)
            compare(findChild(studio, "note:panelOpacity").text, "")
        }

        function test_integerField() {
            typeInto(show("panelHeight"), "320")
            compare(studio.draft.panelHeight, 320)
            typeInto(show("panelHeight"), "320.5")
            compare(studio.draft.panelHeight, 320)
            compare(findChild(studio, "note:panelHeight").text, "Enter a whole number")
        }

        function test_editingBackToLiveClearsDraft() {
            typeInto(show("panelHeight"), "320")
            compare(studio.pendingCount, 1)
            typeInto(show("panelHeight"), "250")
            compare(studio.pendingCount, 0)
        }

        function test_switchEditsDraft() {
            const sw = show("disableBlur")
            verify(sw.enabled)
            mouseClick(sw)
            compare(studio.draft.disableBlur, 1)
            mouseClick(sw)
            compare(studio.draft.disableBlur, undefined)
        }

        function test_applyThenUndo() {
            typeInto(show("panelOpacity"), "50")
            typeInto(show("panelHeight"), "320")
            applyDraft()
            compare(studio.pendingCount, 0)
            compare(fakeSetup.fakeValue("panelOpacity"), 0.5)
            compare(fakeSetup.fakeValue("panelHeight"), 320)
            compare(studio.live.panelHeight, 320)
            compare(findChild(studio, "status").text, "Applied to this session, but not saved yet")
            verify(!focused() || focused().visualFocus !== true) // no ring for pointer users
            click("undo")
            waitIdle()
            compare(fakeSetup.fakeValue("panelOpacity"), 1)
            compare(fakeSetup.fakeValue("panelHeight"), 250)
            verify(!fakeSetup.controller.canUndo)
        }

        function test_conflictRefreshesAndKeepsDraft() {
            typeInto(show("panelOpacity"), "50")
            fakeSetup.setFakeValue("panelOpacity", 0.3)
            applyDraft()
            compare(fakeSetup.evalCount(), 0)
            compare(studio.live.panelOpacity, 0.3)
            compare(studio.draft.panelOpacity, 0.5)
            verify(findChild(studio, "status").text.indexOf("changed outside") >= 0)
        }

        function test_failedApplyIsVisibleAndReverted() {
            typeInto(show("panelOpacity"), "50")
            typeInto(show("panelHeight"), "320")
            fakeSetup.rejectWrites("panelOpacity")
            applyDraft()
            compare(fakeSetup.fakeValue("panelHeight"), 250)
            compare(studio.pendingCount, 2)
            compare(studio.statusIsError, true)
            verify(findChild(studio, "status").text.indexOf("everything was restored") >= 0)
        }

        function test_discardClearsDraftAndErrors() {
            typeInto(show("panelOpacity"), "50")
            typeInto(show("panelOpacity"), "900")
            studio.discard()
            compare(studio.pendingCount, 0)
            compare(findChild(studio, "note:panelOpacity").text, "")
        }

        function test_readOnlySettingsExplainWhy() {
            findChild(studio, "search").text = "animationScrollSpeed"
            wait(0)
            verify(!findChild(studio, "number:animationScrollSpeed").visible)
            verify(!findChild(studio, "slider:animationScrollSpeed").visible)
            verify(findChild(studio, "note:animationScrollSpeed").text.indexOf("config reload") >= 0)
            findChild(studio, "search").text = "adaptiveHeight"
            wait(0)
            verify(!findChild(studio, "switch:adaptiveHeight").visible)
            compare(findChild(studio, "note:adaptiveHeight").text, "Not implemented by the plugin")
            compare(studio.edit("panelColor", 1), "not_writable")
        }

        function test_unreadValuesAreNotEditable() {
            fakeSetup.reset()
            studio = createTemporaryObject(studioComponent, host, { controller: fakeSetup.controller, pt: false })
            const field = show("panelHeight") // nothing read yet
            verify(!field.enabled)
            compare(studio.edit("panelHeight", 300), "baseline_missing")
        }

        function test_messagesFollowTheLanguage() {
            typeInto(show("panelOpacity"), "500")
            studio.pt = true
            compare(findChild(studio, "note:panelOpacity").text, "Valor fora do intervalo permitido")
            studio.discard()
            typeInto(show("panelHeight"), "320")
            applyDraft()
            compare(findChild(studio, "status").text, "Aplicado nesta sessão, mas ainda não salvo")
            studio.pt = false
            compare(findChild(studio, "status").text, "Applied to this session, but not saved yet")
        }

        function test_everyStorageCodeIsTranslated() {
            for (const code of ["saved", "nothing_to_save", "removed", "restored", "saved_not_active", "restored_not_active",
                                "not_integrated", "session_pending", "file_conflict", "file_busy", "file_verify_failed", "unrecognized",
                                "newer_format", "unreadable", "backup_failed", "backup_missing", "backup_invalid", "write_failed",
                                "invalid_payload", "profile_created", "profile_created_partial", "profile_updated", "profile_updated_partial",
                                "profile_renamed", "profile_removed", "profile_recovered", "profile_imported", "profile_exported",
                                "profile_unread", "profile_unrecognized", "profile_invalid", "profile_unreadable", "profile_empty",
                                "profile_name_invalid", "profile_name_taken", "profile_conflict", "profile_busy",
                                "profile_verify_failed", "profile_export_failed"]) {
                studio.pt = false
                studio.report({ ok: false, code: code })
                const english = studio.status
                verify(english.indexOf("Error: ") < 0, code)
                studio.pt = true
                verify(studio.status !== english && studio.status.indexOf("Erro: ") < 0, code)
            }
        }

        function test_portugueseStrings() {
            studio.pt = true
            typeInto(show("panelOpacity"), "500")
            compare(findChild(studio, "note:panelOpacity").text, "Valor fora do intervalo permitido")
            studio.discard()
            typeInto(show("panelOpacity"), "50")
            compare(findChild(studio, "status").text, "1 alteração no rascunho")
        }

        function test_closeDuringWrite() {
            const win = createTemporaryObject(mainComponent, host)
            verify(win)
            tryCompare(win, "visible", true)
            verify(fakeSetup.controller.apply({panelHeight: 310}))
            verify(fakeSetup.controller.busy)
            win.close()
            verify(win.visible)
            waitIdle()
            compare(fakeSetup.fakeValue("panelHeight"), 310)
            // Applied but not saved: closing asks first, and staying is the default.
            win.close()
            verify(win.visible)
            const dialog = findChild(win, "leaveDialog")
            tryCompare(dialog, "opened", true)
            findChild(dialog.contentItem, "dialogCancel").clicked()
            tryCompare(dialog, "opened", false)
            verify(win.visible)
            win.close()
            tryCompare(dialog, "opened", true)
            findChild(dialog.contentItem, "dialogAccept").clicked()
            tryCompare(win, "visible", false)
        }

        function test_timeoutRequiresRefresh() {
            fakeSetup.timeoutWrites()
            typeInto(show("panelHeight"), "310")
            const apply = findChild(studio, "apply")
            applyDraft()
            verify(studio.statusIsError)
            verify(!studio.hasLive("panelHeight"))
            verify(!apply.enabled)
            compare(studio.pendingCount, 1)
            mouseClick(findChild(studio, "refresh"))
            waitIdle()
            verify(studio.hasLive("panelHeight"))
            verify(apply.enabled)
            compare(fakeSetup.evalCount(), 1)
        }

        // Reopens the file-backed state with the loading line present.
        function integrate() {
            fakeSetup.integrate()
            fakeSetup.controller.refresh()
            waitIdle()
        }

        function applyValue(key, text) {
            typeInto(show(key), text)
            applyDraft()
        }

        function openStorage() {
            findChild(studio, "search").text = ""
            studio.page = 9
            wait(0)
            verify(findChild(studio, "storagePanel").visible)
        }

        function test_savingIsExplainedUntilIntegrated() {
            applyValue("panelHeight", "320")
            verify(!findChild(studio, "save").visible)
            click("enableSaving")
            verify(findChild(studio, "storagePanel").visible)
            verify(findChild(studio, "integrationCard").visible)
            compare(findChild(studio, "integrationLine").text, 'pcall(require, "horizon-studio")')
        }

        function test_saveRemoveAndRestore() {
            integrate()
            const save = findChild(studio, "save")
            verify(!save.enabled)
            typeInto(show("panelHeight"), "320")
            verify(!save.enabled) // a draft must be applied first
            applyDraft()
            verify(save.enabled)
            click("save")
            waitIdle()
            compare(findChild(studio, "status").text, "Saved. It stays after a restart.")
            verify(!save.enabled && !findChild(studio, "undo").enabled)
            verify(findChild(studio, "state:panelHeight").text === "Saved by Studio")

            fakeSetup.reloadConfig()
            openStorage()
            verify(!findChild(studio, "integrationCard").visible)
            mouseClick(findChild(studio, "remove:panelHeight"))
            waitIdle()
            compare(fakeSetup.fakeValue("panelHeight"), 250)
            compare(Object.keys(studio.savedValues).length, 0)

            const restore = findChild(studio, "restore:0")
            mouseClick(restore)
            compare(restore.text, "Confirm") // nothing happens before confirming
            compare(fakeSetup.fakeValue("panelHeight"), 250)
            mouseClick(restore)
            waitIdle()
            compare(fakeSetup.fakeValue("panelHeight"), 320)
            compare(studio.savedValues.panelHeight, 320)
        }

        function test_fileChangesWaitForSession() {
            integrate()
            applyValue("panelHeight", "320")
            click("save")
            waitIdle()
            applyValue("panelOpacity", "0.5")
            openStorage()
            verify(findChild(studio, "sessionHint").visible)
            verify(!findChild(studio, "remove:panelHeight").enabled)
        }

        function test_handEditedFileIsExplained() {
            fakeSetup.editManagedFile("-- mine")
            integrate()
            applyValue("panelHeight", "320")
            click("save")
            waitIdle()
            verify(studio.statusIsError)
            openStorage()
            verify(findChild(studio, "savedInfo").text.indexOf("edited by hand") >= 0)
        }

        function profile(name) {
            return fakeSetup.controller.profiles.items.find(p => p.name === name)
        }
        function status() { return findChild(studio, "status").text }
        function createProfile(name) {
            const field = findChild(studio, "profileName")
            field.text = name
            click("profileCreate")
            waitIdle()
            return profile(name)
        }

        // Using a profile is only ever a draft: the compositor changes at apply.
        function test_profileGoesThroughReview() {
            openStorage()
            verify(!findChild(studio, "profileCreate").enabled)
            const work = createProfile("Work")
            verify(work)
            compare(status(), "Work: Profile created with the active values")
            compare(findChild(studio, "profileName").text, "")
            compare(findChild(studio, "profileState:" + work.id).text, "In use: same as the active values")
            verify(!findChild(studio, "profileUse:" + work.id).visible)

            applyValue("panelHeight", "320")
            applyValue("panelOpacity", "50")
            openStorage()
            compare(findChild(studio, "profileState:" + work.id).text, "2 settings differ from the active values")
            const writes = fakeSetup.evalCount()
            click("profileUse:" + work.id)
            verify(studio.reviewing)
            compare(Object.keys(studio.draft).sort(), ["panelHeight", "panelOpacity"])
            compare(studio.draft.panelHeight, 250)
            compare(fakeSetup.evalCount(), writes)
            compare(fakeSetup.fakeValue("panelHeight"), 320)
            applyDraft()
            compare(fakeSetup.fakeValue("panelHeight"), 250)
            compare(fakeSetup.fakeValue("panelOpacity"), 1)
        }

        function test_profileAsksBeforeReplacingTheDraft() {
            openStorage()
            const work = createProfile("Work")
            applyValue("panelHeight", "320")
            typeInto(show("workspaceGap"), "7")
            const before = JSON.stringify(studio.draft)
            openStorage()
            verify(findChild(studio, "profileDraftHint").visible)
            click("profileUse:" + work.id)
            compare(JSON.stringify(studio.draft), before)
            compare(findChild(studio, "profileUse:" + work.id).text, "Replace the draft")
            click("profileUse:" + work.id)
            compare(studio.draft, { panelHeight: 250 })
        }

        function test_profileUpdateRenameRemoveRecover() {
            openStorage()
            const id = createProfile("Work").id
            applyValue("panelHeight", "320")
            openStorage()
            click("profileMore:" + id)
            click("profileUpdate:" + id)
            compare(profile("Work").values.panelHeight, 250) // asks first
            click("profileUpdate:" + id)
            waitIdle()
            compare(profile("Work").values.panelHeight, 320)
            typeInto(findChild(studio, "profileRename:" + id), "Office")
            waitIdle()
            compare(profile("Office").id, id)
            verify(findChild(studio, "profileRemove:" + id).visible) // still open
            click("profileRemove:" + id)
            compare(fakeSetup.controller.profiles.items.length, 1)
            click("profileRemove:" + id)
            waitIdle()
            compare(fakeSetup.controller.profiles.items.length, 0)
            click("profileCopies")
            click("profileRecover:0")
            waitIdle()
            compare(profile("Office").id, id)
            compare(fakeSetup.fakeValue("panelHeight"), 320)
        }

        function test_profileExportAndImport() {
            openStorage()
            const work = createProfile("Work")
            const section = findChild(studio, "profileSection")
            section.exportTo(work.id, fakeSetup.fileUrl(""))
            waitIdle()
            verify(/^Work: Profile exported and checked at \/.*\/Work\.json$/.test(status()), status())
            compare(JSON.parse(fakeSetup.readFile("Work.json")).values.panelHeight, 250)
            section.importFrom(fakeSetup.fileUrl("Work.json"))
            waitIdle()
            compare(status(), "Work (2): Profile imported. Nothing was applied.")
            compare(profile("Work (2)").values, work.values)
            compare(fakeSetup.evalCount(), 0)
        }

        function test_invalidImportIsExplained() {
            openStorage()
            const section = findChild(studio, "profileSection")
            const head = '{"format":"horizon-studio-profile","version":1,"name":"<img src=x>","values":'
            section.importFrom(fakeSetup.writeFile("bad.json", head + '{"panelHeight":"x","panelOpacity":9}}'))
            waitIdle()
            verify(studio.statusIsError)
            compare(status(), Strings.pick(studio.byKey.panelHeight.name, false) + ": Enter a number. The profile has invalid data. Nothing was changed. (2 settings)")
            compare(fakeSetup.controller.profiles.items.length, 0)
            compare(studio.pendingCount, 0)
            show("panelOpacity")
            compare(findChild(studio, "note:panelOpacity").text, "") // the live setting is fine
            // Names come from files: shown literally, never as markup.
            openStorage()
            section.importFrom(fakeSetup.writeFile("ok.json", head + '{"panelHeight":300}}'))
            waitIdle()
            const label = findChild(studio, "profile:" + profile("<img src=x>").id)
            compare(label.textFormat, Text.PlainText)
        }

        function test_profileWithUnreadValuesSaysSo() {
            openStorage()
            const work = createProfile("Work")
            applyValue("panelHeight", "320")
            fakeSetup.breakReads("panelOpacity")
            click("refresh")
            waitIdle()
            openStorage()
            click("profileUse:" + work.id)
            compare(studio.draft, { panelHeight: 250 })
            verify(studio.statusIsError)
            verify(status().indexOf("stayed out of the draft") >= 0)
        }

        // The longest names, every action open, smallest window, both languages.
        function test_profilesFitSmallWindows_data() { return [{ tag: "en", pt: false }, { tag: "pt", pt: true }] }
        function test_profilesFitSmallWindows(row) {
            host.width = 850; host.height = 600
            studio.pt = row.pt
            openStorage()
            const wide = "W".repeat(60)
            const id = createProfile(wide).id
            createProfile("Palavras comuns que juntas chegam perto do limite de sessenta")
            applyValue("panelHeight", "320")
            openStorage()
            click("profileMore:" + id)
            const section = findChild(studio, "profileSection")
            for (const asking of ["", "use:" + id, "update:" + id, "remove:" + id]) {
                section.confirming = asking
                wait(20)
                checkFit(studio, "profiles " + asking)
                const found = controls(section, [])
                verify(found.length >= 10)
                for (let a = 0; a < found.length; ++a) {
                    const p = found[a].mapToItem(section, 0, 0, found[a].width, found[a].height)
                    verify(p.x >= 0 && p.x + p.width <= section.width + 1, found[a].objectName + " inside")
                    for (let b = a + 1; b < found.length; ++b) {
                        const q = found[b].mapToItem(section, 0, 0, found[b].width, found[b].height)
                        verify(p.x + p.width <= q.x + 1 || q.x + q.width <= p.x + 1 || p.y + p.height <= q.y + 1 || q.y + q.height <= p.y + 1,
                               found[a].objectName + " over " + found[b].objectName)
                    }
                }
            }
            section.confirming = ""
            for (const name of ["profileUpdate:" + id, "profileUpdate:" + id, "profileCopies"]) {
                wait(50) // the list is rebuilt after each write
                findChild(studio, name).forceActiveFocus() // scrolls it into view
                click(name)
                waitIdle()
            }
            verify(section.showCopies)
            checkFit(studio, "copies")
            host.width = 1180; host.height = 820
        }

        // Create, use, apply and delete a profile without the pointer.
        function test_profilesByKeyboard() {
            const press = name => {
                for (let n = 0; n < 80 && focused().objectName !== name; ++n)
                    keyClick(Qt.Key_Tab)
                compare(focused().objectName, name)
                keyClick(Qt.Key_Return)
                waitIdle()
                wait(20)
                verify(focused() && focused().visible && focused().enabled, "focus survives " + name)
            }
            studio.focusSearch()
            press("page:9")
            for (let n = 0; n < 80 && focused().objectName !== "profileName"; ++n)
                keyClick(Qt.Key_Tab)
            for (const ch of "Work")
                keyClick(ch)
            keyClick(Qt.Key_Return)
            waitIdle()
            const id = profile("Work").id
            applyValue("panelHeight", "320")
            openStorage()
            press("profileUse:" + id)
            verify(studio.reviewing)
            press("apply")
            compare(fakeSetup.fakeValue("panelHeight"), 250)
            press("page:9")
            press("profileMore:" + id)
            press("profileRemove:" + id)
            compare(focused().objectName, "profileRemove:" + id) // stays put to confirm
            press("profileRemove:" + id)
            compare(fakeSetup.controller.profiles.items.length, 0)
        }

        function test_searchFindsSynonymsWithoutAccents() {
            const keys = () => studio.filtered.map(e => e.key)
            const search = findChild(studio, "search")
            search.text = "espacamento"
            verify(keys().indexOf("workspaceGap") >= 0)
            search.text = "transparência painel"
            verify(keys().indexOf("panelOpacity") >= 0)
            search.text = "PANELHEIGHT"
            compare(keys(), ["panelHeight"])
            search.text = "zzz"
            compare(keys().length, 0)
        }

        function test_keyboardShortcuts() {
            const search = findChild(studio, "search")
            typeInto(show("panelHeight"), "320")
            const field = findChild(studio, "number:panelHeight")
            verify(field.activeFocus)
            keyClick(Qt.Key_K, Qt.ControlModifier) // from inside another field
            verify(search.activeFocus)
            findChild(studio, "language").forceActiveFocus()
            keyClick(Qt.Key_K, Qt.ControlModifier) // from anywhere else
            verify(search.activeFocus)
            search.text = "panel"
            keyClick(Qt.Key_Escape)
            compare(search.text, "")
            studio.review()
            keyClick(Qt.Key_Escape)
            verify(!studio.reviewing)
            compare(studio.pendingCount, 1) // leaving the review keeps the draft
        }

        function test_reviewShowsChangesAndLeavesOut() {
            typeInto(show("panelHeight"), "320")
            typeInto(show("panelOpacity"), "50")
            click("review")
            compare(studio.filtered.length, 2)
            compare(findChild(studio, "state:panelHeight").text, "250 px  \u2192  320 px")
            compare(findChild(studio, "state:panelOpacity").text, "100%  \u2192  50%")
            click("drop:panelHeight")
            compare(studio.pendingCount, 1)
            click("drop:panelOpacity")
            verify(!studio.reviewing) // nothing left to review
        }

        function test_statesAreDistinct() {
            integrate()
            typeInto(show("panelHeight"), "320")
            const state = () => findChild(studio, "state:panelHeight").text
            verify(state().indexOf("Draft") === 0)
            applyDraft()
            show("panelHeight")
            compare(state(), "Applied to this session, not saved yet")
            click("save")
            waitIdle()
            compare(state(), "Saved by Studio")
        }

        function test_choicesAndSpecialValues() {
            findChild(studio, "search").text = "workspaceLabelMode"
            wait(0)
            click("option:workspaceLabelMode:2")
            compare(studio.draft.workspaceLabelMode, 2)
            const gap = show("workspaceGap")
            compare(gap.text, "Same as margin")
            typeInto(gap, "20")
            compare(studio.draft.workspaceGap, 20)
            typeInto(gap, "same as margin")
            compare(studio.draft.workspaceGap, undefined)
            // Hyprland counts tenths of a second; people read milliseconds.
            typeInto(show("overrideAnimSpeed"), "250")
            compare(studio.draft.overrideAnimSpeed, 2.5)
        }

        function test_defaultButtonDraftsTheDefault() {
            fakeSetup.setFakeValue("panelHeight", 400)
            fakeSetup.controller.refresh()
            waitIdle()
            show("panelHeight")
            click("default:panelHeight")
            compare(studio.draft.panelHeight, 250)
            compare(fakeSetup.evalCount(), 0)
        }

        // Same arithmetic as the plugin's Render.cpp.
        function test_previewFollowsTheDraft() {
            const preview = findChild(studio, "preview")
            compare(preview.tileHeight, 250 - 2 * 12)
            typeInto(show("panelHeight"), "400")
            compare(preview.tileHeight, 400 - 2 * 12)
            typeInto(show("workspaceHeight"), "200")
            compare(preview.tileHeight, 200)
            compare(preview.count, studio.val("showNewWorkspace") ? 4 : 3)
            // Borders sit outside the thumbnail, as measured on the plugin.
            fakeSetup.setFakeValue("workspaceActiveBorderSize", 8)
            fakeSetup.controller.refresh()
            waitIdle()
            const tile = findChild(preview, "previewTile:0"), border = findChild(preview, "previewBorder:0")
            compare(border.width, tile.width + 2 * border.border.width)
            compare(fakeSetup.evalCount(), 0) // never writes
        }

        function luminance(c) {
            const f = v => v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4)
            return 0.2126 * f(c.r) + 0.7152 * f(c.g) + 0.0722 * f(c.b)
        }
        function contrast(a, b) {
            const x = luminance(a), y = luminance(b)
            return (Math.max(x, y) + 0.05) / (Math.min(x, y) + 0.05)
        }
        function openRules(windows) {
            fakeSetup.openWindows(JSON.stringify((windows || ["discord", "Spotify", "org.gnome.Calculator"]).map(c => ({ class: c, initialClass: c, title: "Window of " + c }))))
            studio.go(8)
            tryVerify(() => findChild(studio, "appRules").visible && !fakeSetup.controller.busy && fakeSetup.controller.openApps.length > 0, 5000)
            wait(20)
        }
        function setLive(per, rules) {
            fakeSetup.setFakeValue("workspacePerWindow", per)
            fakeSetup.setFakeValue("workspaceAppRules", rules)
            fakeSetup.controller.refresh()
            waitIdle()
        }

        function test_rulesFromOpenAppsToSaved() {
            failOnWarning(/AppRulesSection/)
            integrate()
            openRules()
            verify(!findChild(studio, "preview").visible)
            compare(findChild(studio, "appAdd:2").text, "Calculator")
            click("appAdd:0")
            compare(studio.draft.workspaceAppRules, "discord=own") // windows are not separated yet
            click("appAdd:0") // the next one took its place
            compare(studio.draft.workspaceAppRules, "discord=own;Spotify=own")
            click("rule:0:group")
            click("rule:1:group") // joins the group that exists
            compare(studio.draft.workspaceAppRules, "discord=group:Group%201;Spotify=group:Group%201")
            compare(findChild(studio, "ruleHelp:0").text, "Opens in the same workspace as Spotify.")
            typeInto(findChild(studio, "ruleGroupName:0"), "Chat; music")
            compare(studio.draft.workspaceAppRules, "discord=group:Chat%3B%20music;Spotify=group:Chat%3B%20music")
            click("ruleNewGroup:1")
            compare(studio.draft.workspaceAppRules, "discord=group:Chat%3B%20music;Spotify=group:Group%201")
            click("ruleGroup:1:0")
            click("switch:workspacePerWindow")
            click("appAdd:0")
            compare(controller().appRules(studio.draft.workspaceAppRules).rules[2].placement, "here") // now an exception
            studio.review()
            compare(findChild(studio, "state:workspaceAppRules").text,
                    "No rules  →  Discord: group Chat; music; Spotify: group Chat; music; Calculator: where I am")
            applyDraft()
            compare(fakeSetup.fakeValue("workspacePerWindow"), 1)
            compare(fakeSetup.fakeValue("workspaceAppRules"), "discord=group:Chat%3B%20music;Spotify=group:Chat%3B%20music;org.gnome.Calculator=here")
            click("save")
            waitIdle()
            compare(studio.savedValues.workspaceAppRules, fakeSetup.fakeValue("workspaceAppRules"))
            verify(fakeSetup.readFile("horizon-studio.lua").indexOf('workspaceAppRules = "discord=group:Chat%3B%20music;') > 0)
        }
        function controller() { return fakeSetup.controller }

        function test_windowLimitGoesWithTheOption() {
            integrate()
            openRules()
            click("switch:workspacePerWindow")
            typeInto(findChild(studio, "number:workspaceWindowLimit"), "3")
            compare(studio.draft.workspaceWindowLimit, 3)
            typeInto(findChild(studio, "number:workspaceWindowLimit"), "0") // no workspace takes zero windows
            verify(studio.draft.workspaceWindowLimit !== 0)
            typeInto(findChild(studio, "number:workspaceWindowLimit"), "3")
            applyDraft()
            compare(fakeSetup.fakeValue("workspaceWindowLimit"), 3)
            click("save")
            waitIdle()
            verify(fakeSetup.readFile("horizon-studio.lua").indexOf("workspaceWindowLimit = 3") > 0)
        }

        function test_rulesTypedRemovedAndUndone() {
            failOnWarning(/AppRulesSection/)
            setLive(0, "mpv=here")
            openRules(["mpv"])
            compare(findChild(studio, "appAdd:0"), null)
            verify(findChild(studio, "appsHint").text !== "")
            typeInto(findChild(studio, "appOther"), "MPV") // already there
            compare(studio.pendingCount, 0)
            typeInto(findChild(studio, "appOther"), "steam app")
            compare(findChild(studio, "appOther").text, "")
            compare(studio.draft.workspaceAppRules, "mpv=here;steam%20app=own")
            click("ruleRemove:0")
            click("ruleRemove:0")
            compare(studio.draft.workspaceAppRules, "")
            verify(focused() && focused().enabled)
            applyDraft()
            compare(fakeSetup.fakeValue("workspaceAppRules"), "")
            click("undo")
            waitIdle()
            compare(fakeSetup.fakeValue("workspaceAppRules"), "mpv=here")
        }

        function test_rulesWrittenByHandAreExplained() {
            setLive(0, " firefox = own ; mpv = sideways")
            openRules()
            verify(findChild(studio, "rulesNotClean").visible)
            compare(findChild(studio, "ruleName:0").text, "Firefox")
            compare(studio.pendingCount, 0) // looking changes nothing
            click("rule:0:here")
            compare(studio.draft.workspaceAppRules, "firefox=here")
            verify(!findChild(studio, "rulesNotClean").visible)
        }

        function test_rulesFromSearchAndUnread() {
            findChild(studio, "search").text = "app rules"
            wait(0)
            click("rules:workspaceAppRules")
            compare(studio.page, 8)
            verify(!findChild(studio, "rules:workspaceAppRules").visible)
            fakeSetup.breakReads("workspaceAppRules")
            fakeSetup.controller.refresh()
            waitIdle()
            verify(!findChild(studio, "appOtherAdd").enabled)
        }

        function test_rulesByKeyboard() {
            openRules()
            studio.focusSearch()
            const press = name => {
                for (let n = 0; n < 80 && focused().objectName !== name; ++n)
                    keyClick(Qt.Key_Tab)
                compare(focused().objectName, name)
                keyClick(Qt.Key_Return)
                wait(20)
                verify(focused() && focused().visible && focused().enabled, "focus survives " + name)
            }
            press("appAdd:0")
            press("rule:0:group")
            compare(focused().objectName, "rule:0:group") // the row stays, and so does the focus
            press("ruleRemove:0")
            compare(studio.pendingCount, 0)
        }

        function test_rulesFitSmallWindows_data() { return [{ tag: "en", pt: false }, { tag: "pt", pt: true }] }
        function test_rulesFitSmallWindows(row) {
            host.width = 850; host.height = 600
            studio.pt = row.pt
            const long = "chrome-" + "abcdefghijklmnop".repeat(4) + "-Default"
            setLive(1, controller().appRulesText([{ app: long, placement: "own", group: "" }, { app: "discord", placement: "group", group: "W".repeat(40) },
                                                  { app: "Spotify", placement: "group", group: "W".repeat(40) }]))
            openRules([long, "org.gnome.Calculator", "steam"])
            checkFit(studio, "rules")
            const found = controls(findChild(studio, "appRules"), []).map(i => ({ n: i.objectName, r: i.mapToItem(studio, 0, 0, i.width, i.height) }))
            verify(found.length > 15)
            for (let a = 0; a < found.length; ++a)
                for (let b = a + 1; b < found.length; ++b) {
                    const p = found[a].r, q = found[b].r
                    verify(p.x + p.width <= q.x + 1 || q.x + q.width <= p.x + 1 || p.y + p.height <= q.y + 1 || q.y + q.height <= p.y + 1, found[a].n + " over " + found[b].n)
                }
            click("rule:0:here")
            studio.review()
            wait(20)
            checkFit(studio, "rules review")
            host.width = 1180; host.height = 820
        }

        function test_contrastInBothThemes() {
            for (const dark of [true, false]) {
                Theme.dark = dark
                for (const back of ["base", "panel", "selected"])
                    for (const ink of ["ink", "secondary", "accent", "danger", "warning", "success"])
                        verify(contrast(Theme[ink], Theme[back]) >= 4.5, (dark ? "dark " : "light ") + ink + " on " + back)
                verify(contrast(Theme.accentInk, Theme.accent) >= 4.5)
                verify(contrast(Theme.ink, Theme.mark) >= 4.5)
                verify(contrast(Theme.edge, Theme.base) >= 3)
                verify(contrast(Theme.focus, Theme.base) >= 3)
            }
            Theme.dark = true
        }

        // Every visible text must fit, and nothing may cross the right edge.
        function checkFit(item, where) {
            if (!item.visible || item.objectName === "preview")
                return
            if (item.truncated === true)
                fail(where + ": truncated \"" + item.text + "\"")
            if (item instanceof Text && item.text !== "" && item.width > 0) {
                const right = item.mapToItem(studio, item.width, 0).x
                verify(right <= studio.width + 1, where + ": \"" + item.text + "\" ends at " + right)
                verify(item.contentWidth <= item.width + 1, where + ": \"" + item.text + "\" overflows its box")
            }
            for (const child of item.children)
                checkFit(child, where)
        }
        function test_nothingIsClipped_data() {
            const rows = []
            for (const size of [[850, 600], [944, 1034], [1280, 720], [1920, 1080]])
                for (const pt of [false, true])
                    rows.push({ tag: size.join("x") + (pt ? " pt" : " en"), w: size[0], h: size[1], pt: pt })
            return rows
        }
        function test_nothingIsClipped(row) {
            host.width = row.w; host.height = row.h
            studio.pt = row.pt
            studio.advanced = true
            for (let page = 0; page < 10; ++page) {
                studio.go(page)
                wait(20)
                checkFit(studio, "page " + page)
            }
            typeInto(show("panelHeight"), "320")
            studio.review()
            wait(20)
            checkFit(studio, "review")
            applyDraft()
            checkFit(studio, "applied")
            host.width = 1180; host.height = 820
        }

        function focused() { return host.Window.window.activeFocusItem }
        function isInside(item, ancestor) {
            for (let i = item; i; i = i.parent)
                if (i === ancestor)
                    return true
            return false
        }

        // Tab reaches every control, in order, named, and scrolled into view.
        function test_tabReachesEverythingInView() {
            host.width = 850; host.height = 600
            studio.advanced = true
            studio.go(1)
            wait(20)
            const list = findChild(studio, "settingsList")
            const expected = studio.filtered.filter(e => e.sessionWritable).map(e => e.key)
            const reached = []
            studio.focusSearch()
            const forward = []
            for (let n = 0; n < 300; ++n) {
                keyClick(Qt.Key_Tab)
                const item = focused()
                verify(item, "focus is never lost")
                if (item.objectName === "search")
                    break
                verify(item.Accessible.name !== "" || (item.text || "") !== "", "named: " + item)
                forward.push(item)
                if (!isInside(item, list))
                    continue
                const top = item.mapToItem(list, 0, 0).y
                verify(top >= -1 && top + item.height <= list.height + 1, item.objectName + " in view at " + top)
                const key = item.objectName.split(":")[1]
                if (key && reached.indexOf(key) < 0)
                    reached.push(key)
            }
            compare(focused().objectName, "search") // full circle
            compare(reached, expected)
            keyClick(Qt.Key_Tab, Qt.ShiftModifier)
            compare(focused(), forward[forward.length - 1])
            host.width = 1180; host.height = 820
        }

        // Draft, review, apply, save and undo without ever touching the pointer.
        function test_wholeFlowByKeyboard() {
            integrate()
            const press = name => {
                for (let n = 0; n < 80 && focused().objectName !== name; ++n)
                    keyClick(Qt.Key_Tab)
                compare(focused().objectName, name)
                keyClick(Qt.Key_Return)
                waitIdle()
                wait(20)
                verify(focused() && focused().visible && focused().enabled, "focus survives " + name)
                verify(focused().visualFocus, "visible focus after " + name)
            }
            keyClick(Qt.Key_K, Qt.ControlModifier)
            for (const ch of "panelheight")
                keyClick(ch)
            const field = findChild(studio, "number:panelHeight")
            for (let n = 0; n < 40 && focused() !== field; ++n)
                keyClick(Qt.Key_Tab)
            keyClick(Qt.Key_A, Qt.ControlModifier)
            for (const ch of "320")
                keyClick(ch)
            keyClick(Qt.Key_Return)
            press("review")
            verify(studio.reviewing)
            press("apply")
            compare(fakeSetup.fakeValue("panelHeight"), 320)
            press("save")
            compare(studio.savedValues.panelHeight, 320)
        }

        function test_escapeRestoresTheFieldFirst() {
            const field = show("panelHeight")
            field.forceActiveFocus()
            field.selectAll()
            keyClick("9")
            keyClick(Qt.Key_Escape)
            compare(field.text, "250")
            verify(field.activeFocus) // keeps the place
            verify(findChild(studio, "search").text !== "")
            keyClick(Qt.Key_Escape)
            compare(findChild(studio, "search").text, "")
        }

        // Interactive controls must not sit on top of each other.
        function controls(item, out) {
            if (!item.visible)
                return out
            if (/^(rule|ruleRemove|ruleGroup|ruleNewGroup|ruleGroupName|appAdd|rules|switch|slider|number|default|option|drop|page|remove|restore|profile[A-Z][A-Za-z]*):/.test(item.objectName)
                || ["search", "refresh", "theme", "language", "advanced", "profileName", "profileCreate", "profileImport", "profileCopies", "review", "discard", "apply", "back", "undo", "save", "appsRefresh", "appOther", "appOtherAdd"].indexOf(item.objectName) >= 0)
                out.push(item)
            for (const child of item.children)
                controls(child, out)
            return out
        }
        function test_controlsDoNotOverlap() {
            host.width = 850; host.height = 600
            studio.advanced = true
            for (let page = 0; page < 10; ++page) {
                studio.go(page)
                wait(20)
                const list = findChild(studio, "settingsList")
                const found = controls(studio, []).map(i => ({ i: i, scrolls: isInside(i, list), r: i.mapToItem(studio, 0, 0, i.width, i.height) }))
                for (let a = 0; a < found.length; ++a)
                    for (let b = a + 1; b < found.length; ++b) {
                        const p = found[a].r, q = found[b].r
                        if (found[a].scrolls === found[b].scrolls)
                            verify(p.x + p.width <= q.x + 1 || q.x + q.width <= p.x + 1 || p.y + p.height <= q.y + 1 || q.y + q.height <= p.y + 1,
                                   "page " + page + ": " + found[a].i.objectName + " over " + found[b].i.objectName)
                    }
            }
            host.width = 1180; host.height = 820
        }

        function test_previewScalesToTheMonitor() {
            const preview = findChild(studio, "preview")
            studio.monitor = Qt.size(2560, 1440)
            compare(preview.tileWidth, (250 - 24) * 2560 / 1440)
            studio.monitor = Qt.size(1080, 1920)
            compare(preview.tileWidth, (250 - 24) * 1080 / 1920)
        }

        SignalSpy { id: frames; signalName: "frameSwapped" }
        function test_noRepaintWhenIdle() {
            wait(400)
            frames.target = host.Window.window
            frames.clear()
            wait(700)
            verify(frames.count <= 1, frames.count + " frames while idle")
        }

        function shot(name) {
            wait(120)
            grabImage(studio).save(fakeSetup.screenshotDir() + "/" + name + ".png")
        }
        function test_zz_capture() {
            if (fakeSetup.screenshotDir() === "")
                skip("set HORIZON_SCREENSHOT_DIR to capture")
            integrate()
            fakeSetup.setFakeValue("panelColor", 0xcc161d2c)
            fakeSetup.setFakeValue("workspaceActiveBorder", 0xffbda9ff)
            fakeSetup.setFakeValue("workspaceActiveBorderSize", 4)
            fakeSetup.controller.refresh()
            waitIdle()
            studio.pt = true
            shot("01-visao-geral")
            typeInto(show("workspaceRounding"), "28")
            typeInto(show("panelOpacity"), "70")
            typeInto(show("panelHeight"), "300")
            studio.go(1)
            shot("02-aparencia-rascunho")
            Theme.dark = false
            shot("03-aparencia-claro")
            Theme.dark = true
            studio.review()
            shot("04-revisar")
            applyDraft()
            studio.go(2)
            shot("05-layout-aplicado")
            click("save")
            waitIdle()
            openStorage()
            shot("06-salvos")
            createProfile("Trabalho")
            createProfile("Apresentação")
            const second = profile("Apresentação").id
            applyValue("panelHeight", "360")
            openStorage()
            shot("12-perfis")
            click("profileMore:" + second)
            shot("13-perfil-acoes")
            click("profileUpdate:" + second)
            click("profileUpdate:" + second)
            waitIdle()
            click("profileCopies")
            shot("14-versoes-anteriores")
            findChild(studio, "profileSection").importFrom(fakeSetup.writeFile("x.json",
                '{"format":"horizon-studio-profile","version":1,"name":"Casa","values":{"panelOpacity":9}}'))
            waitIdle()
            shot("15-importacao-recusada")
            click("profileUse:" + profile("Trabalho").id)
            shot("16-perfil-em-revisao")
            studio.discard()
            openStorage()
            host.width = 850; host.height = 600
            Theme.dark = false
            shot("17-perfis-850-claro")
            Theme.dark = true
            host.width = 1180; host.height = 820
            setLive(1, "discord=group:Conversa;Spotify=group:Conversa;org.gnome.Calculator=here")
            openRules(["discord", "Spotify", "org.gnome.Calculator", "firefox", "steam", "org.telegram.desktop"])
            shot("18-janelas-e-apps")
            click("rule:2:own")
            studio.review()
            shot("19-regras-em-revisao")
            studio.discard()
            host.width = 850; host.height = 600
            studio.pt = false
            Theme.dark = false
            openRules(["firefox", "steam"])
            shot("20-windows-850-light")
            Theme.dark = true
            studio.pt = false
            host.width = 850; host.height = 600
            studio.go(5)
            shot("07-interactions-850")
            Theme.dark = false
            studio.go(3)
            shot("08-workspaces-850-light")
            Theme.dark = true
            studio.pt = true
            findChild(studio, "search").text = "opacidade"
            shot("09-busca-850")
            studio.advanced = true
            host.width = 944; host.height = 1034
            studio.go(4)
            shot("10-animacoes-avancado-944")
            host.width = 1920; host.height = 1080
            studio.advanced = false
            studio.go(0)
            shot("11-visao-geral-1920")
            host.width = 1180; host.height = 820
        }
    }
}
