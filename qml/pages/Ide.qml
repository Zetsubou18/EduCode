import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import "../components" as C
Rectangle {
 id: ide; objectName: "idePage"
 color: C.Theme.background
 property string fileDropPath: ""
 property string dragLabel: ""
 property real dragX: 0
 property real dragY: 0
 property int tabDropIndex: -1
 function dragFeedback(area, x, y, label) { var p=area.mapToItem(ide,x,y);dragX=p.x;dragY=p.y;dragLabel=label; }
 Rectangle { z: 1000; visible: ide.dragLabel!==""; x: ide.dragX+14; y: ide.dragY+16; width: dragText.implicitWidth+28; height: 34; radius: 6; color: C.Theme.surface; border.color: C.Theme.accent; opacity: .94
  Text { id: dragText; anchors.centerIn: parent; text: ide.dragLabel; color: C.Theme.text; font.pixelSize: 12 }
 }
 property bool explorerOpen: true
 property real explorerExtent: 246
 property real savedExplorerWidth: 246
 property real widthBeforeTeacher: 246
 property bool teacherExpandedExplorer: false
 Behavior on explorerExtent { NumberAnimation { duration: 180; easing.type: Easing.InOutCubic } }
 function toggleExplorer(){if(explorerOpen){savedExplorerWidth=explorer.width;explorerExtent=0;}else explorerExtent=Math.max(175,savedExplorerWidth);explorerOpen=!explorerOpen;}
 property int bottomTab: 0
 property real extentBeforePackages: 235
 property bool packagesExpanded: false
 onBottomTabChanged: {
  if(bottomTab===3&&!packagesExpanded){extentBeforePackages=bottomPanelExtent;packagesExpanded=true;bottomPanelExtent=Math.max(bottomPanelExtent,height*.55);}
  else if(bottomTab!==3&&packagesExpanded){packagesExpanded=false;bottomPanelExtent=extentBeforePackages;}
 }
 property real bottomPanelExtent: 235
 property real expandedBottomPanelExtent: 235
 property bool bottomPanelCollapsed: false
 property bool terminalLoaded: false
 property string contextPath: ""
 property var pluginMenuItems: {var rows=[];backend.plugins.forEach(function(p){if(p.enabled)(p.contextMenu||[]).forEach(function(item){rows.push({label:item.label,command:item.command,id:p.id});});});return rows;}
 function extensionOf(name,extension){if(name===".env"||name.indexOf(".env.")===0)return "env";return String(extension||name.split(".").pop()).toLowerCase();}
 function fileIcon(name,extension){var ext=extensionOf(name,extension);var builtIn={py:"python",md:"markdown",json:"json",ui:"ui",bat:"bat",env:"env"}[ext];return builtIn ? appBase+"assets/icons/"+builtIn+".svg" : "";}
 signal fileActionRequested(string operation,string path)
 Behavior on bottomPanelExtent { NumberAnimation { duration: 180; easing.type: Easing.InOutCubic } }
 Timer { id: bottomPanelTransition; interval: 210 }
 function toggleBottomPanel(){bottomPanelTransition.restart();if(bottomPanelCollapsed){bottomPanelExtent=Math.max(120,expandedBottomPanelExtent);bottomPanelCollapsed=false;}else{expandedBottomPanelExtent=Math.max(120,bottomPanel.height);bottomPanelExtent=40;bottomPanelCollapsed=true;}}
 function showBottomPanel(index){bottomTab=index;if(index===1)terminalLoaded=true;if(bottomPanelCollapsed)toggleBottomPanel();}
 ColumnLayout {
  anchors.fill: parent; spacing: 0
  Rectangle {
   Layout.fillWidth: true; Layout.preferredHeight: 56; color: C.Theme.sidebar
   RowLayout {
    anchors.fill: parent; anchors.leftMargin: 16; anchors.rightMargin: 16; spacing: 8
    C.ActionButton { glyph: "home"; subtle: true; hint: backend.translate("Главная",backend.configuration["general.language"]); onClicked: backend.home() }
    C.ActionButton { glyph: "folder"; subtle: true; hint: backend.translate("Скрыть / показать проводник",backend.configuration["general.language"]); onClicked: ide.toggleExplorer() }
     Rectangle { width: 1; height: 22; color: C.Theme.border }
    Item { Layout.fillWidth: true }
    Text { text: backend.projectName; color: C.Theme.text; font.pixelSize: 14; font.weight: Font.Medium }
    Item { Layout.fillWidth: true }
    C.Select {
     id: targetSelect; Layout.preferredWidth: 190; textRole: "name"
     model: [{name:backend.translate("Текущий файл",backend.configuration["general.language"]),path:""}].concat(backend.runTargets)
     currentIndex: {for(var i=0;i<model.length;i++)if(model[i].path===backend.runTarget)return i;return 0;}
     onActivated: backend.setRunTarget(model[index].path)
    }
     C.ActionButton { glyph: backend.running ? "stop" : "play"; ink: backend.running ? C.Theme.error : C.Theme.green; subtle: true; hint: backend.running ? "Остановить" : "Запустить · F5"; onClicked: { if(backend.running)backend.stop();else {ide.showBottomPanel(0);backend.run();} } }
    C.ActionButton { glyph: "search"; subtle: true; hint: backend.translate("Поиск в проекте и библиотеках · Ctrl+P",backend.configuration["general.language"]); onClicked: backend.command("quickOpen") }
    C.ActionButton { glyph: "file"; subtle: true; hint: backend.translate("Разделить редактор · Ctrl+Alt+S",backend.configuration["general.language"]); onClicked: backend.command("split") }
    C.ActionButton { glyph: "settings"; subtle: true; hint: backend.translate("Настройки",backend.configuration["general.language"]); onClicked: backend.settings() }
   }
  }
  Rectangle { Layout.fillWidth: true; height: 1; color: C.Theme.border }
  Item {
   Layout.fillWidth: true; Layout.fillHeight: true
   RightDock { id: rightDock; anchors.fill: parent; z: 2 }
  SplitView {
   anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom; width: parent.width-rightDock.occupiedWidth; orientation: Qt.Horizontal
   handle: Rectangle { implicitWidth: ide.explorerOpen ? 6 : 0; color: SplitHandle.hovered ? C.Theme.hover : C.Theme.sidebar; Rectangle { anchors.centerIn: parent; width: 1; height: parent.height; color: C.Theme.border } }
   Rectangle {
    id: explorer; clip: true
    SplitView.preferredWidth: ide.explorerExtent; SplitView.minimumWidth: 0; SplitView.maximumWidth: 440; color: C.Theme.sidebar
    Connections { target: ide; function onExplorerExtentChanged(){explorer.SplitView.preferredWidth=ide.explorerExtent;} }
    ColumnLayout {
     anchors.fill: parent; anchors.margins: 12; spacing: 10
     RowLayout {
      Text { text: backend.translate("ПРОЕКТ",backend.configuration["general.language"]); color: C.Theme.muted; font.pixelSize: 10; font.letterSpacing: 1.4; Layout.fillWidth: true }
      C.ActionButton { glyph: "add"; subtle: true; implicitHeight: 28; implicitWidth: 28; hint: backend.translate("Создать файл",backend.configuration["general.language"]); onClicked: ide.fileActionRequested("newFile",backend.projectPath) }
      C.ActionButton { glyph: "more"; subtle: true; implicitHeight: 28; implicitWidth: 28; onClicked: {ide.contextPath=backend.projectPath;fileMenu.popup(parent,0,parent.height);} }
     }
     RowLayout { Layout.fillWidth: true; spacing: 4
      C.Input { id: search; Layout.fillWidth: true; placeholderText: backend.translate("Поиск файлов",backend.configuration["general.language"]); implicitHeight: 32; font.pixelSize: 12; selectByMouse: true; onTextChanged: backend.filterFiles(text) }
      C.ActionButton { visible: search.text!==""; glyph: "close"; subtle: true; implicitWidth: 30; implicitHeight: 30; hint: backend.translate("Очистить поиск",backend.configuration["general.language"]); onClicked: {search.clear();search.forceActiveFocus();} }
     }
     Item {
      Layout.fillWidth: true; Layout.fillHeight: true
      MouseArea { anchors.fill: parent; acceptedButtons: Qt.RightButton; onClicked: {ide.contextPath=backend.projectPath;fileMenu.popup(this,mouse.x,mouse.y);} }
     ListView {
      id: tree; anchors.fill: parent; clip: true; model: backend.files
      delegate: Rectangle {
       width: tree.width; height: 31; radius: 5
       color: ide.fileDropPath===modelData.path || backend.activePath===modelData.path ? C.Theme.accentSurface : rowMouse.containsMouse ? C.Theme.hover : "transparent"
       opacity: rowMouse.pressed&&rowMouse.moved ? 0.65 : 1
       Behavior on opacity { NumberAnimation { duration: 100 } }
       RowLayout {
        anchors.fill: parent; anchors.leftMargin: modelData.depth*14+4; anchors.rightMargin: 6; spacing: 6
        C.Icon { name: modelData.expanded ? "down" : "chevron"; visible: modelData.directory; size: 11; color: C.Theme.muted; Layout.preferredWidth: 10 }
         Image { property string iconSource: modelData.directory ? appBase+"assets/icons/folder.svg" : ide.fileIcon(modelData.name,modelData.extension); source: iconSource; visible: iconSource!==""; Layout.preferredWidth: 17; Layout.preferredHeight: 17 }
         C.Icon { visible: !modelData.directory&&ide.fileIcon(modelData.name,modelData.extension)===""; name: "file"; size: 16; color: C.Theme.muted }
        Text { text: modelData.name; color: C.Theme.text; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
       }
       MouseArea { id: rowMouse; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.LeftButton|Qt.RightButton; property real pressX: 0; property real pressY: 0; property bool moved: false
         onPressed: {pressX=mouse.x;pressY=mouse.y;moved=false;}
         onPositionChanged: {if(pressed&&pressedButtons===Qt.LeftButton&&(Math.abs(mouse.x-pressX)>7||Math.abs(mouse.y-pressY)>7))moved=true;if(pressed&&moved){ide.dragFeedback(rowMouse,mouse.x,mouse.y,modelData.name);var p=mapToItem(tree.contentItem,mouse.x,mouse.y);var i=tree.indexAt(p.x,p.y);var row=i>=0?backend.files[i]:null;ide.fileDropPath=row?(row.directory?row.path:row.path.substring(0,row.path.lastIndexOf("/"))):backend.projectPath;}}
         onCanceled: {moved=false;ide.dragLabel="";ide.fileDropPath="";}
         preventStealing: true
         onReleased: {ide.dragLabel="";ide.fileDropPath="";if(!moved||mouse.button!==Qt.LeftButton)return;var point=mapToItem(tree.contentItem,mouse.x,mouse.y);var targetIndex=tree.indexAt(point.x,point.y);var destination=backend.projectPath;if(targetIndex>=0){var target=backend.files[targetIndex];destination=target.directory ? target.path : target.path.substring(0,target.path.lastIndexOf("/"));}if(destination!==modelData.path)backend.fileOperation("move",modelData.path,destination);}
         onClicked: { if(moved)return;if(mouse.button===Qt.RightButton){ide.contextPath=modelData.path;fileMenu.popup(rowMouse,mouse.x,mouse.y);}else if(modelData.directory)backend.toggleFolder(modelData.path);else backend.openFile(modelData.path); }
       }
      }
      ScrollBar.vertical: ScrollBar {}
     }
     }
     Rectangle { Layout.fillWidth: true; height: 1; color: C.Theme.border }
     TeacherPanel { Layout.fillHeight: false; Layout.preferredHeight: panelHeight; Layout.minimumHeight: panelHeight; Layout.fillWidth: true; Layout.maximumHeight: ide.height*0.65 }
    }
   }
   SplitView {
    SplitView.fillWidth: true; orientation: Qt.Vertical
    handle: Rectangle { implicitHeight: 8; color: SplitHandle.hovered || SplitHandle.pressed ? C.Theme.hover : C.Theme.background; Rectangle { anchors.centerIn: parent; width: parent.width; height: 1; color: SplitHandle.hovered ? C.Theme.accent : C.Theme.border } }
    Item {
     SplitView.fillHeight: true; SplitView.minimumHeight: 180
     ColumnLayout {
      anchors.fill: parent; spacing: 0
      Rectangle {
       Layout.fillWidth: true; Layout.preferredHeight: 40; color: C.Theme.background
        ListView {
         id: tabsList
        anchors.fill: parent; orientation: ListView.Horizontal; model: backend.tabs; clip: true
        delegate: Rectangle {
         width: Math.max(130,tabName.implicitWidth+70); height: 40
         opacity: tabMouse.pressed&&tabMouse.moved ? .5 : 1
         Behavior on opacity { NumberAnimation { duration: 100 } }
         Rectangle { z: 3; width: 3; height: parent.height; color: C.Theme.accent; visible: ide.tabDropIndex===index }
         color: modelData.path===backend.activePath ? C.Theme.editor : tabMouse.containsMouse ? C.Theme.surface : "transparent"
         Rectangle { height: 2; width: parent.width; color: C.Theme.accent; visible: modelData.path===backend.activePath }
         RowLayout {
          anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 7; spacing: 8
           Image { property string iconSource: ide.fileIcon(modelData.name,""); visible: iconSource!==""; source: iconSource; Layout.preferredWidth: 15; Layout.preferredHeight: 15 }
           C.Icon { visible: ide.fileIcon(modelData.name,"")===""; name: "file"; size: 14; color: C.Theme.muted }
          Text { id: tabName; text: modelData.name; color: modelData.path===backend.activePath ? C.Theme.text : C.Theme.muted; font.pixelSize: 12; Layout.fillWidth: true }
          Text { visible: modelData.modified; text: "●"; color: C.Theme.accent; font.pixelSize: 8 }
          C.ActionButton { glyph: "close"; implicitWidth: 24; implicitHeight: 24; subtle: true; hint: backend.translate("Закрыть",backend.configuration["general.language"]); onClicked: backend.closeTab(modelData.path); z: 2 }
         }
         MouseArea { id: tabMouse; anchors.fill: parent; anchors.rightMargin: 34; hoverEnabled: true; z: 1; preventStealing: true; property real pressX: 0; property bool moved: false; property int targetIndex: index
          onPressed: {pressX=mouse.x;moved=false;targetIndex=index;}
          onPositionChanged: {if(!pressed||Math.abs(mouse.x-pressX)<8)return;moved=true;ide.dragFeedback(tabMouse,mouse.x,mouse.y,modelData.name);var point=mapToItem(tabsList.contentItem,mouse.x,mouse.y);var target=tabsList.indexAt(point.x,point.y);if(target>=0){targetIndex=target;ide.tabDropIndex=target;}}
          onCanceled: {moved=false;ide.dragLabel="";ide.tabDropIndex=-1;}
          onReleased: {ide.dragLabel="";ide.tabDropIndex=-1;if(moved&&targetIndex!==index)backend.moveTab(modelData.path,targetIndex);else if(!moved)backend.openFile(modelData.path);}
         }
        }
       }
      }
      C.EmbeddedView { id: code; Layout.fillWidth: true; Layout.fillHeight: true; resource: "editor.html?v=20261202-final1&lang="+backend.configuration["general.language"]; visible: backend.tabs.length>0 }
      Item { Layout.fillWidth: true; Layout.fillHeight: true; visible: backend.tabs.length===0
       Column { anchors.centerIn: parent; spacing: 16
        Text { text: backend.translate("Начните с файла",backend.configuration["general.language"]); color: C.Theme.muted; font.pixelSize: 23; anchors.horizontalCenter: parent.horizontalCenter }
        Text { text: backend.translate("Откройте файл в дереве проекта\nили используйте Ctrl+P",backend.configuration["general.language"]); color: C.Theme.faint; font.pixelSize: 13; horizontalAlignment: Text.AlignHCenter; anchors.horizontalCenter: parent.horizontalCenter }
       }
      }
     }
    }
    Rectangle {
     id: bottomPanel
     SplitView.preferredHeight: ide.bottomPanelExtent; SplitView.minimumHeight: 40; color: C.Theme.background; clip: true
     onHeightChanged: if(!bottomPanelTransition.running&&Math.abs(height-ide.bottomPanelExtent)>2){ide.bottomPanelExtent=height;if(height>44){ide.bottomPanelCollapsed=false;ide.expandedBottomPanelExtent=height;}}
     ColumnLayout {
      anchors.fill: parent; spacing: 0
      Rectangle {
       Layout.fillWidth: true; Layout.preferredHeight: 40; color: C.Theme.sidebar
       RowLayout {
        anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 12; spacing: 4
        Repeater { model: [{label:"Консоль Python",icon:"console"},{label:"Терминал",icon:"terminal"},{label:"Проблемы",icon:"problems"},{label:"Библиотеки",icon:"packages"}].map(function(item){item.label=backend.translate(item.label,backend.configuration["general.language"]);return item;})
          C.ActionButton { text: modelData.label+(index===2&&backend.problems.length>0 ? "  "+backend.problems.length : ""); glyph: modelData.icon; subtle: true; ink: ide.bottomTab===index ? C.Theme.text : C.Theme.faint; implicitHeight: 30; onClicked: ide.showBottomPanel(index) }
        }
        Item { Layout.fillWidth: true }
        C.ActionButton { visible: backend.configuration["ai.askButtons"]&&(ide.bottomTab===2&&backend.problems.length>0||ide.bottomTab===0&&backend.consoleHasError); text: backend.translate("Спросить Лиру",backend.configuration["general.language"]); glyph: "ai"; implicitHeight: 30; onClicked: backend.askAi(ide.bottomTab===2 ? "Разбери текущие проблемы редактора, найди причину и предложи или внеси исправление." : "В консоли Python появилась ошибка. Прочитай консоль и связанный код, найди причину и исправь её.") }
         C.ActionButton { glyph: "down"; implicitHeight: 30; implicitWidth: 30; subtle: true; hint: backend.translate(ide.bottomPanelCollapsed ? "Развернуть нижнюю панель" : "Свернуть нижнюю панель",backend.configuration["general.language"]); onClicked: ide.toggleBottomPanel() }
       }
      }
      Item {
       Layout.fillWidth: true; Layout.fillHeight: true
       C.EmbeddedView { objectName: "pythonConsole"; anchors.fill: parent; resource: "terminal.html?console"; visible: ide.bottomTab===0 }
       Loader { anchors.fill: parent; active: ide.terminalLoaded; visible: ide.bottomTab===1; sourceComponent: C.EmbeddedView { resource: "terminal.html" } }
       ListView {
        anchors.fill: parent; anchors.margins: 12; visible: ide.bottomTab===2; model: backend.problems; clip: true
        delegate: Rectangle {
         width: ListView.view.width; height: Math.max(40,problemMessage.implicitHeight+16); radius: 4; color: problemMouse.containsMouse ? C.Theme.hover : "transparent"
         RowLayout { anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 8; anchors.topMargin: 5; anchors.bottomMargin: 5; spacing: 10; z: 1
          Text { text: modelData.severity===1 ? "●" : "▲"; color: modelData.severity===1 ? C.Theme.error : "#d2b080"; font.pixelSize: 12 }
           Text { id: problemMessage; text: modelData.message; color: C.Theme.text; font.pixelSize: 12; Layout.fillWidth: true; wrapMode: Text.Wrap; maximumLineCount: 4; elide: Text.ElideRight }
           Text { text: modelData.path.split("/").pop()+":"+modelData.line+":"+modelData.column; color: C.Theme.faint; font.pixelSize: 11; Layout.alignment: Qt.AlignVCenter }
           C.ActionButton { glyph: "copy"; subtle: true; implicitWidth: 26; implicitHeight: 26; Layout.alignment: Qt.AlignVCenter; hint: backend.translate("Копировать",backend.configuration["general.language"]); onClicked: backend.copyText(modelData.message) }
         }
         MouseArea { id: problemMouse; anchors.fill: parent; hoverEnabled: true; z: 0; onDoubleClicked: backend.openFile(modelData.path,modelData.line,modelData.column) }
        }
        Text { anchors.centerIn: parent; text: backend.translate("Проблем в текущем файле не найдено",backend.configuration["general.language"]); color: C.Theme.faint; visible: backend.problems.length===0; font.pixelSize: 12 }
        ScrollBar.vertical: ScrollBar {}
       }
       Loader { anchors.fill: parent; active: ide.bottomTab===3; visible: ide.bottomTab===3; sourceComponent: Packages {} }
      }
     }
    }
   }
  }
  }
  Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 26; color: "#232427"
   RowLayout { anchors.fill: parent; anchors.leftMargin: 14; anchors.rightMargin: 14
    Item { Layout.fillWidth: true }
    Rectangle {
     Layout.preferredWidth: backend.backgroundTasks.length>0 ? 270 : 88; Layout.preferredHeight: 22; radius: 4; color: taskMouse.containsMouse ? C.Theme.hover : "transparent"
     RowLayout { anchors.fill: parent; anchors.leftMargin: 7; anchors.rightMargin: 7; spacing: 8
      Text { Layout.fillWidth: true; text: backend.backgroundTasks.length>0 ? backend.taskSummary : "Готово"; color: backend.backgroundTasks.length>0 ? C.Theme.muted : C.Theme.faint; font.pixelSize: 10; elide: Text.ElideRight }
      C.TaskProgress { visible: backend.backgroundTasks.length>0; Layout.preferredWidth: 92; Layout.preferredHeight: 5; value: backend.overallProgress }

      Text { visible: backend.backgroundTasks.length>0; text: backend.backgroundTasks.length>1 ? backend.backgroundTasks.length : ""; color: C.Theme.faint; font.pixelSize: 9 }
     }
      MouseArea { id: taskMouse; anchors.fill: parent; hoverEnabled: true; onClicked: { if(taskPopup.opened) taskPopup.close(); else if(backend.backgroundTasks.length>0) taskPopup.open(); } }
    }
   }
  }
  Popup {
   id: taskPopup
   x: Math.max(8,ide.width-width-12)
   y: Math.max(8,ide.height-height-32)
   width: Math.min(430,ide.width-16)
   height: Math.min(Math.max(112,58+taskList.contentHeight),Math.max(112,ide.height-52))
   padding: 12
   closePolicy: Popup.CloseOnEscape|Popup.CloseOnPressOutside
   transformOrigin: Item.BottomRight
   enter: Transition { ParallelAnimation { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 150; easing.type: Easing.OutCubic } NumberAnimation { property: "scale"; from: 0.96; to: 1; duration: 170; easing.type: Easing.OutCubic } } }
   exit: Transition { ParallelAnimation { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: 110; easing.type: Easing.InCubic } NumberAnimation { property: "scale"; from: 1; to: 0.98; duration: 110; easing.type: Easing.InCubic } } }
   Behavior on height { NumberAnimation { duration: 160; easing.type: Easing.InOutCubic } }
   background: Rectangle { color: C.Theme.surface; border.color: C.Theme.border; radius: 8 }
   contentItem: ColumnLayout {
     spacing: 10
     RowLayout { Layout.fillWidth: true; Text { text: "Фоновые задачи"; color: C.Theme.text; font.pixelSize: 14; font.weight: Font.DemiBold; Layout.fillWidth: true } C.ActionButton { glyph: "close"; subtle: true; implicitWidth: 26; implicitHeight: 26; onClicked: taskPopup.close() } }
     ListView {
      id: taskList; Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 10; model: backend.backgroundTasks
      delegate: ColumnLayout { width: taskList.width-(taskList.ScrollBar.vertical.visible ? 8 : 0); height: 62; spacing: 4
       RowLayout { Layout.fillWidth: true; Text { text: modelData.title||"Задача"; color: C.Theme.text; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight } Text { text: (modelData.progress||0)+"%"; color: C.Theme.faint; font.pixelSize: 10 } }
       C.TaskProgress { Layout.fillWidth: true; value: modelData.progress||0 }
       Text { text: modelData.detail||""; color: C.Theme.muted; font.pixelSize: 10; Layout.fillWidth: true; elide: Text.ElideRight }
      }
      ScrollBar.vertical: ScrollBar { policy: taskList.contentHeight>taskList.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
     }
    }
   }
   Connections { target: backend; function onTasksChanged(){ if(backend.backgroundTasks.length===0&&taskPopup.opened)taskPopup.close(); } }
 }
 Menu {
  id: fileMenu
  z: 1000
  width: 240
  background: Rectangle { color: C.Theme.surface; radius: 7; border.color: C.Theme.border }
  padding: 4
  C.ContextMenuItem { text: backend.translate("Новый файл…",backend.configuration["general.language"]); onTriggered: ide.fileActionRequested("newFile",ide.contextPath) }
  C.ContextMenuItem { text: backend.translate("Новая папка…",backend.configuration["general.language"]); onTriggered: ide.fileActionRequested("newFolder",ide.contextPath) }
  C.ContextMenuSeparator {}
  C.ContextMenuItem { enabled: ide.contextPath!==backend.projectPath; text: backend.translate("Переименовать…",backend.configuration["general.language"]); onTriggered: ide.fileActionRequested("rename",ide.contextPath) }
  C.ContextMenuItem { enabled: ide.contextPath!==backend.projectPath; text: backend.translate("Переместить в корзину…",backend.configuration["general.language"]); onTriggered: ide.fileActionRequested("delete",ide.contextPath) }
  C.ContextMenuSeparator {}
  C.ContextMenuItem { text: backend.translate("Копировать",backend.configuration["general.language"]); onTriggered: backend.fileOperation("copy",ide.contextPath) }
  C.ContextMenuItem { enabled: ide.contextPath!==backend.projectPath; text: backend.translate("Вырезать",backend.configuration["general.language"]); onTriggered: backend.fileOperation("cut",ide.contextPath) }
  C.ContextMenuItem { text: backend.translate("Вставить",backend.configuration["general.language"]); onTriggered: backend.fileOperation("paste",ide.contextPath) }
  C.ContextMenuSeparator {}
  C.ContextMenuItem { text: backend.translate("Показать в проводнике",backend.configuration["general.language"]); onTriggered: backend.fileOperation("reveal",ide.contextPath) }
  C.ContextMenuSeparator {}
  Repeater { model: ide.pluginMenuItems
   C.ContextMenuItem { text: modelData.label; onTriggered: backend.pluginAction(modelData.id,modelData.command) }
  }
 }
 Connections { target: backend.teacher; function onChanged(){
   if(backend.teacher.role==="teacher" && !ide.teacherExpandedExplorer && ide.explorerOpen && explorer.width<300){
    ide.widthBeforeTeacher=explorer.width; ide.teacherExpandedExplorer=true; ide.explorerExtent=320;
   }else if(backend.teacher.role==="idle" && ide.teacherExpandedExplorer){
    if(Math.abs(explorer.width-320)<15)ide.explorerExtent=ide.widthBeforeTeacher;
    ide.teacherExpandedExplorer=false;
   }
 } }
 Connections { target: backend; function onStateChanged(){if(backend.running)ide.bottomTab=0;} function onEditorCommand(name){if(name==="toggleExplorer")ide.toggleExplorer();} function onPanelRequested(index){ide.showBottomPanel(index);} }
}
