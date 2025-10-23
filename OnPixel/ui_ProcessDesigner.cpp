#include "ui_ProcessDesigner.h"

#include "DockManager.h"
#include "DockWidget.h"
#include "VariablePanel.h"
#include "ObjectController.h"


inline void process::UiHelper::setupUi(QWidget* win)
{
    if (win->objectName().isEmpty())
        win->setObjectName(QString::fromUtf8("设计器"));
    win->resize(800, 600);

    queue_ = new ProcessScheduler(win);

    ads::CDockManager::setConfigFlag(ads::CDockManager::FocusHighlighting, true);
    ads::CDockManager::setAutoHideConfigFlags({ ads::CDockManager::DefaultAutoHideConfig });

    QVBoxLayout* mainLayout = new QVBoxLayout(win);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);
    win->setLayout(mainLayout);

    // toolBar 固定顶部
    QWidget* toolBar = new QWidget(win);
    toolBar->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    QHBoxLayout* topLayout = new QHBoxLayout(toolBar);
    topLayout->setAlignment(Qt::AlignLeft);
    topLayout->setContentsMargins(5, 5, 5, 5);
    topLayout->setSpacing(10);

    // 添加工具按钮
    auto createToolButton = [](const QString& icon) {
        QToolButton* btn = new QToolButton;
        btn->setIcon(QIcon(icon));
        btn->setIconSize(QSize(16, 16));
        btn->setToolButtonStyle(Qt::ToolButtonIconOnly);
        btn->setStyleSheet(R"(
                    QToolButton {
                        border: none; background: transparent;
                    }
                    QToolButton:pressed {
                        background-color: rgb(142, 229, 235);
                })");
        return btn;
    };

    start_btn_ = createToolButton(":/resource/start.svg");
    pause_btn_ = createToolButton(":/resource/pause.svg");
    reset_btn_ = createToolButton(":/resource/reset.svg");
    apply_btn_ = new QToolButton;
    apply_btn_->setText("应用");
    apply_btn_->setCheckable(true);
    apply_btn_->setFixedHeight(24);
    apply_btn_->setStyleSheet(R"(
                QToolButton {
                    background-color: rgb(0, 120, 215);
                    border: 2px; 
                    border-radius: 2px;
                    color: white;
                }
                QToolButton:checked {
                    background-color: rgb(131, 220, 96);
                    color: black;
                }
            )");

    topLayout->addWidget(start_btn_);
    topLayout->addWidget(pause_btn_);
    topLayout->addWidget(reset_btn_);
    topLayout->addWidget(apply_btn_);

    toolBar->setLayout(topLayout);
    mainLayout->insertWidget(0, toolBar); // 顶部固定

    // 创建 DockManager（主体内容区域）
    manager_ = new ads::CDockManager(win);
    mainLayout->addWidget(manager_);

    // 创建 central scene view
    central_ = new SceneView(win);
    central_->setClearEvt(true);

    ads::CDockWidget* centralDock = new ads::CDockWidget("Central");
    centralDock->setWidget(central_);
    centralDock->setFeature(ads::CDockWidget::DockWidgetFeature::DockWidgetClosable, false); // 中央不可关闭
    manager_->setCentralWidget(centralDock);

    // 添加 VariablePanel
    panel_ = new VariablePanel(win);
    variables_panel_dock_ = new ads::CDockWidget("运行变量");
    variables_panel_dock_->setFeature(ads::CDockWidget::DockWidgetFeature::DockWidgetClosable, false);
    variables_panel_dock_->setWidget(panel_);
    manager_->addDockWidget(ads::RightDockWidgetArea, variables_panel_dock_);
    variables_panel_dock_->setMinimumWidth(300);

    // 添加 ObjectController
    controller_ = new ObjectController(win);
    controller_dock_ = new ads::CDockWidget("属性详情");
    controller_dock_->setFeature(ads::CDockWidget::DockWidgetFeature::DockWidgetClosable, false);
    controller_dock_->setWidget(controller_);
    manager_->addDockWidget(ads::BottomDockWidgetArea, controller_dock_, variables_panel_dock_->dockAreaWidget());

    // 添加 workflow thumbnail 缩略图栏
    workflow_ = new WorkflowPanel;
    workflow_->onFocusOut = [this]() {
        for (auto th : btn2proc_.keys())
            th->setChecked(false);
    };

    layout_ = new QHBoxLayout(workflow_);
    layout_->setAlignment(Qt::AlignLeft);
    layout_->setContentsMargins(5, 5, 5, 5);
    layout_->setSpacing(10);
    workflow_->setLayout(layout_);

    // 放在 scroll 区域
    auto scrollArea = new QScrollArea;
    scrollArea->setWidgetResizable(true);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scrollArea->setWidget(workflow_);

    // 添加为 dock
    thumbnail_dock_ = new ads::CDockWidget("工作流");
    thumbnail_dock_->setFeature(ads::CDockWidget::DockWidgetFeature::DockWidgetClosable, false);
    thumbnail_dock_->setWidget(scrollArea);
    manager_->addDockWidget(ads::BottomDockWidgetArea, thumbnail_dock_);
    thumbnail_dock_->setMinimumHeight(100);

    retranslateUi(win);
    QMetaObject::connectSlotsByName(win);
}

inline void process::UiHelper::retranslateUi(QWidget* win)
{
    win->setWindowTitle(QWidget::tr("算法设计器"));
}
