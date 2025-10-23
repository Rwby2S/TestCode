#include "ui_PixelEditor.h"

#include "DockAreaWidget.h"
#include "SceneView.h"
#include "Drawable.h"
#include "DockManager.h"
#include "ListVIew.h"


inline void pixel::UiHelper::setupUi(QMainWindow* win)
{
    if (win->objectName().isEmpty())
        win->setObjectName(QString::fromUtf8("主窗口"));
    win->resize(600, 400);

    ads::CDockManager::setConfigFlag(ads::CDockManager::FocusHighlighting, true);
    ads::CDockManager::setAutoHideConfigFlags({ ads::CDockManager::DefaultAutoHideConfig });

    menu_bar_ = new QMenuBar(win);
    menu_bar_->setObjectName(QString::fromUtf8("菜单栏"));
    win->setMenuBar(menu_bar_);

    main_tool_bar_ = new QToolBar(win);
    main_tool_bar_->setObjectName(QString::fromUtf8("工具栏"));
    win->addToolBar(Qt::TopToolBarArea, main_tool_bar_);
    //mainToolBar->setIconSize(QSize(20, 20)); // 统一设置工具栏中所有按钮的图标大小

    open_file_ = new QAction(QIcon(":/resource/open.png"), "打开文件", main_tool_bar_);
    open_folder_ = new QAction(QIcon(":/resource/open.png"), "打开文件夹", main_tool_bar_);
    save_anno_ = new QAction(QIcon(":/resource/save.png"), "保存(S)", main_tool_bar_);
    save_anno_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_S));
    main_tool_bar_->addAction(open_file_);
    main_tool_bar_->addAction(open_folder_);
    main_tool_bar_->addAction(save_anno_);
    main_tool_bar_->addSeparator();

    new_circle_ = new QAction(QIcon(":/resource/objects.png"), "创建圆形", main_tool_bar_);
    new_ellipse_ = new QAction(QIcon(":/resource/objects.png"), "创建椭圆", main_tool_bar_);
    new_rectangle_ = new QAction(QIcon(":/resource/objects.png"), "创建矩形", main_tool_bar_);
    new_polygon_ = new QAction(QIcon(":/resource/objects.png"), "创建多边形", main_tool_bar_);
    act_edit_ = new QAction(QIcon(":/resource/objects.png"), "编辑节点", main_tool_bar_);
    act_design_ = new QAction(QIcon(":/resource/objects.png"), "算法设计", main_tool_bar_);
    act_variables_ = new QAction(QIcon(":/resource/edit.png"), "用户变量", main_tool_bar_);

    main_tool_bar_->addAction(new_circle_);
    main_tool_bar_->addAction(new_ellipse_);
    main_tool_bar_->addAction(new_rectangle_);
    main_tool_bar_->addAction(new_polygon_);
    main_tool_bar_->addAction(act_edit_);
    main_tool_bar_->addAction(act_design_);
    main_tool_bar_->addAction(act_variables_);
    main_tool_bar_->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);

    status_bar_ = new QStatusBar(win);
    status_bar_->setObjectName(QString::fromUtf8("状态栏"));
    win->setStatusBar(status_bar_);

    manager_ = new ads::CDockManager(win);
    win->setCentralWidget(manager_);

    main_dock_ = new ads::CDockWidget("主视图", manager_);
    auto* centralArea = manager_->setCentralWidget(main_dock_);
    centralArea->setAllowedAreas(ads::NoDockWidgetArea);

    central_ = new SceneView(win);
    central_->setObjectName(QString::fromUtf8("主视图"));
    main_dock_->setWidget(central_);

    label_dock_ = new ads::CDockWidget("标签", manager_);
    label_dock_->setMinimumWidth(200);
    label_dock_->setMinimumSizeHintMode(ads::CDockWidget::MinimumSizeHintFromContent);
    label_dock_->setFeature(ads::CDockWidget::DockWidgetFeature::DockWidgetClosable, false);
    manager_->addDockWidget(ads::RightDockWidgetArea, label_dock_);
    label_view_ = new LabelListView(win);
    label_dock_->setWidget(label_view_);
    //labelDock->dockAreaWidget()->setAllowedAreas(ads::TopDockWidgetArea | ads::BottomDockWidgetArea | ads::CenterDockWidgetArea);

    shape_dock_ = new ads::CDockWidget("形状", manager_);
    shape_dock_->setMinimumWidth(200);
    shape_dock_->setMinimumHeight(200);
    shape_dock_->setMinimumSizeHintMode(ads::CDockWidget::MinimumSizeHintFromContent);
    shape_dock_->setFeature(ads::CDockWidget::DockWidgetFeature::DockWidgetClosable, false);
    manager_->addDockWidget(ads::BottomDockWidgetArea, shape_dock_, label_dock_->dockAreaWidget());
    shape_view_ = new ShapeListView(win);
    shape_dock_->setWidget(shape_view_);
    //shapeDock->dockAreaWidget()->setAllowedAreas(ads::TopDockWidgetArea | ads::BottomDockWidgetArea | ads::CenterDockWidgetArea);

    file_dock_ = new ads::CDockWidget("文件列表", manager_);
    file_dock_->setMinimumWidth(200);
    file_dock_->setMinimumHeight(200);
    file_dock_->setFeature(ads::CDockWidget::DockWidgetFeature::DockWidgetClosable, false);
    manager_->addDockWidget(ads::BottomDockWidgetArea, file_dock_, shape_dock_->dockAreaWidget());
    file_view_ = new FileListView(win);
    file_dock_->setWidget(file_view_);
    //fileDock->dockAreaWidget()->setAllowedAreas(ads::TopDockWidgetArea | ads::BottomDockWidgetArea | ads::CenterDockWidgetArea);

    retranslateUi(win);
    QMetaObject::connectSlotsByName(win);
}

inline void pixel::UiHelper::retranslateUi(QMainWindow* win)
{
    win->setWindowTitle(QMainWindow::tr("元件编辑器"));
}
