#pragma once

#include <QMainWindow>
#include <QMenuBar>
#include <QStatusBar>
#include <QToolBar>
#include <QWidget>
#include <QGridLayout>
#include <QFileDialog>
#include <QLabel>

#include "ListView.h"

#pragma warning(disable : 4996)

namespace ads {
    class CDockManager;
    class CDockWidget;
}

namespace pixel
{
    class ONPIXEL_EXPORT UiHelper
    {
    public:
        QMenuBar* menu_bar_;
        QToolBar* main_tool_bar_;
        QStatusBar* status_bar_;
        QAction* open_file_;
        QAction* open_folder_;
        QAction* save_anno_;
        QAction* new_circle_;
        QAction* new_ellipse_;
        QAction* new_rectangle_;
        QAction* new_polygon_;
        QAction* act_edit_;
        QAction* act_design_;
        QAction* act_variables_;

        ads::CDockManager* manager_;
        SceneView* central_;
        ads::CDockWidget* main_dock_;
        ads::CDockWidget* label_dock_;
        LabelListView* label_view_;
        ads::CDockWidget* shape_dock_;
        ShapeListView* shape_view_;
        ads::CDockWidget* file_dock_;
        FileListView* file_view_;

        void setupUi(QMainWindow* win); // setupUi

        void retranslateUi(QMainWindow* win); // retranslateUi
    };

}
