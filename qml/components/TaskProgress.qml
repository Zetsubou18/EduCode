import QtQuick 2.15
import QtQuick.Controls 2.15
ProgressBar {
 id: control
 from: 0; to: 100
 indeterminate: value < 100
 onIndeterminateChanged: if (!indeterminate) bar.x = 0
 background: Rectangle { implicitHeight: 4; radius: 2; color: Theme.border }
 contentItem: Item {
  implicitHeight: 4; clip: true
  Rectangle {
   id: bar
   width: control.indeterminate ? parent.width * 0.32 : parent.width * control.visualPosition
   height: parent.height; radius: 2; color: Theme.accent
   x: 0
   NumberAnimation on x {
    running: control.indeterminate && control.visible
    loops: Animation.Infinite; from: -bar.width; to: control.width; duration: 1100
   }
  }
 }
}
