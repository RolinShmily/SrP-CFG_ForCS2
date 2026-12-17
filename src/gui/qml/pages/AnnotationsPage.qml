import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import HuskarUI.Basic
import SrPGui
import "../components"

Item {
    id: page
    property var selection: []
    function t(key) { return OverviewController.tr(key, OverviewController.currentLang); }
    function guideState(id) {
        for (let guide of AnnotationsController.guides) if (guide.id === id) return guide;
        return {id:id,name:id,directory:"",installed:false,matches:false,command:""};
    }
    function selectMap(id, checked) {
        let next = selection.filter(x => x !== id);
        if (checked) next.push(id);
        selection = next;
    }
    onVisibleChanged: {
        if (visible) {
            AnnotationsController.refresh();
        }
    }
    Connections { target: AnnotationsController; function onActionCompleted() { page.selection = []; } }
    RowLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 16
        Flickable {
            id: scroll
            Layout.preferredWidth: Math.max(300, Math.min(490, page.width * 0.37))
            Layout.fillHeight: true
            contentWidth: width
            contentHeight: content.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            ScrollBar.vertical: HusScrollBar {}
            ColumnLayout {
                id: content
                width: scroll.width - 8
                spacing: 14
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    AppIcon { source: AppIcons.map; size: 22; color: MetaTheme.textPrimary }
                    Text { font.family: MetaTheme.fontFamily; text: page.t("annotations.title"); font.pixelSize: 22; font.bold: true; color: MetaTheme.textPrimary }
                }
                PackagePanel { Layout.fillWidth: true; packageId: "annotations" }
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: maps.implicitHeight + 32
                    color: MetaTheme.cardBg
                    border.color: MetaTheme.cardBorder
                    radius: MetaTheme.radiusLg
                    ColumnLayout {
                        id: maps
                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                        anchors.margins: 16
                        spacing: 12
                        ColumnLayout {
                            Layout.fillWidth: true
                            visible: OverviewController.annotationsPath.length > 0
                            spacing: 4
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Text {
                                    font.family: MetaTheme.fontFamily
                                    text: page.t("annotations.target_dir")
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: MetaTheme.textSecondary
                                }
                                Item { Layout.fillWidth: true }
                                AppButton {
                                    objectName: "annotationsOpenDirButton"
                                    text: page.t("annotations.open_dir")
                                    svgIcon: AppIcons.folderOpen
                                    sizeHint: "small"
                                    type: HusButton.Type_Text
                                    onClicked: OverviewController.openPath(OverviewController.annotationsPath)
                                }
                            }
                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: 30
                                radius: MetaTheme.radiusMd
                                color: MetaTheme.surfaceSoft
                                Text {
                                    anchors.fill: parent
                                    anchors.leftMargin: 10
                                    anchors.rightMargin: 10
                                    verticalAlignment: Text.AlignVCenter
                                    text: OverviewController.annotationsPath
                                    font.family: "Consolas"
                                    font.pixelSize: 11
                                    color: MetaTheme.textSecondary
                                    elide: Text.ElideMiddle
                                    HoverHandler { id: targetPathHover }
                                    HusToolTip { visible: targetPathHover.hovered; text: OverviewController.annotationsPath }
                                }
                            }
                            Rectangle { Layout.fillWidth: true; Layout.topMargin: 4; height: 1; color: MetaTheme.divider }
                        }
                        Repeater {
                            model: AnnotationsController.guideIds
                            ColumnLayout {
                                id: guideItem
                                required property int index
                                required property string modelData
                                property var guide: page.guideState(modelData)
                                Layout.fillWidth: true
                                spacing: 6
                                RowLayout {
                                    Layout.fillWidth: true
                                    HusCheckBox {
                                        objectName: "guideChoice_" + guideItem.guide.id
                                        text: guideItem.guide.name
                                        colorText: MetaTheme.textPrimary
                                        colorIndicator: checked ? MetaTheme.starkBlack : MetaTheme.cardBg
                                        checked: page.selection.indexOf(guideItem.guide.id) >= 0
                                        onClicked: page.selectMap(guideItem.guide.id, checked)
                                    }
                                    Item { Layout.fillWidth: true }
                                    Text { font.family: MetaTheme.fontFamily;
                                        text: page.t(guideItem.guide.installed ? (guideItem.guide.matches ? "annotations.installed" : "annotations.different") : "annotations.not_installed")
                                        color: guideItem.guide.installed ? MetaTheme.statusSuccess : MetaTheme.textTertiary
                                        font.pixelSize: 10
                                    }
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8
                                    AppButton {
                                        text: page.t("annotations.edit")
                                        svgIcon: AppIcons.pencil
                                        sizeHint: "small"
                                        onClicked: AnnotationsController.setSelectedFileIndex(guideItem.index)
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: guideItem.guide.directory || ""
                                        font.family: "Consolas"
                                        font.pixelSize: 11
                                        color: MetaTheme.textTertiary
                                        elide: Text.ElideRight
                                        verticalAlignment: Text.AlignVCenter
                                        HoverHandler { id: guideDirHover }
                                        HusToolTip { visible: guideDirHover.hovered && (guideItem.guide.directory || "").length > 0; text: guideItem.guide.directory || "" }
                                    }
                                }
                                Rectangle { Layout.fillWidth: true; height: 1; color: MetaTheme.divider }
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            AppButton {
                                objectName: "annotationDeployButton"
                                Layout.fillWidth: true
                                text: page.t("valve.assemble")
                                type: HusButton.Type_Primary
                                svgIcon: AppIcons.check
                                enabled: page.selection.length > 0 && !PackageController.busy && OverviewController.annotationsPath.length > 0
                                onClicked: AnnotationsController.deployGuides(page.selection, false)
                            }
                            AppButton {
                                Layout.fillWidth: true
                                text: page.t("valve.unload")
                                svgIcon: AppIcons.trash
                                enabled: page.selection.length > 0 && !PackageController.busy && OverviewController.annotationsPath.length > 0
                                onClicked: removeModal.openWarning()
                            }
                        }
                        Text { font.family: MetaTheme.fontFamily; Layout.fillWidth: true; text: page.t("annotations.note"); font.pixelSize: 11; color: MetaTheme.textTertiary; wrapMode: Text.WordWrap }
                        Text { font.family: MetaTheme.fontFamily; visible: OverviewController.annotationsPath.length === 0; Layout.fillWidth: true; text: page.t("annotations.no_target"); font.pixelSize: 11; color: MetaTheme.statusWarning; wrapMode: Text.WordWrap }
                    }
                }
            }
        }
        MediaEditorPanel { Layout.fillWidth: true; Layout.fillHeight: true; controller: AnnotationsController; pageVisible: page.visible }
    }
    AppModal {
        id: removeModal
        title: page.t("annotations.remove_title")
        description: page.t("annotations.remove_desc")
        confirmText: page.t("valve.unload")
        cancelText: page.t("valve.cancel")
        onConfirm: { close(); AnnotationsController.deployGuides(page.selection, true); }
        onCancel: close()
    }
}
