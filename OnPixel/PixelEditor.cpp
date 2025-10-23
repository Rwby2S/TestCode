#include "PixelEditor.h"
#include "ui_PixelEditor.h"

#include "KeyEvent.h"

#include "XProcess.h"
#include "ProcessDesigner.h"
#include "ui_ProcessDesigner.h"
#include "ShapePropertyEditor.h"

#include "DockManager.h"
#include "DockWidget.h"
#include "ObjectController.h"
#include "VariablePanel.h"

#include "utils/blobs.h"
#include "utils/imgconvert.h"

static QString desktopPath = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
using namespace pixel;

inline QVector<Drawable*> __extract_shapes_from(const QVariantMap& userData)
{
    QVector<Drawable*> shapes;
    for (const auto& key : userData.keys())
    {
        if (userData[key].canConvert<QVariantList>())
        {
            for (const auto& variant : userData[key].value<QVariantList>())
            {
                Drawable* shape = new Drawable("", QColor(144, 144, 144), "polygon");
                const auto& shp = variant.value<ShapeT>();
                for (const auto& pt : shp.get())
                {
                    QPointF pos(pt.x, pt.y);
                    shape->addPoint(pos);
                }
                shapes.append(shape);
            }
        }
    }
    return shapes;
}

PixelEditor::PixelEditor(QWidget* parent) :
    QMainWindow(parent), helper_(new UiHelper)
{
    KeyEventFilter* filter = new KeyEventFilter(qApp); // qApp 是父对象
    qApp->installEventFilter(filter);
    connect(filter, &KeyEventFilter::shortcutTriggered, this, &PixelEditor::handleShortcut);

    helper_->setupUi(this);
    helper_->label_view_->setRelatedView(helper_->central_, helper_->shape_view_);
    helper_->shape_view_->setRelatedView(helper_->central_, helper_->label_view_);
    helper_->file_view_->setRelatedView(helper_->central_, helper_->label_view_, helper_->shape_view_);

    // 连接信号槽
    connect(helper_->open_file_, &QAction::triggered, this, [&]() {
        // 打开文件对话框
        QString filePath = QFileDialog::getOpenFileName(
            this,
            "打开文件",
            desktopPath,
            "图像文件 (*.png *.jpg *.jpeg *.bmp);;所有文件 (*.*)");

        if (!filePath.isEmpty())
            helper_->file_view_->addFile(filePath, true);
    });

    connect(helper_->open_folder_, &QAction::triggered, this, [&]() {
        QString dirPath = QFileDialog::getExistingDirectory(
            this,
            "选择文件夹",
            desktopPath,
            QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);

        if (!dirPath.isEmpty())
            helper_->file_view_->setFolder(dirPath);
    });

    connect(helper_->save_anno_, &QAction::triggered, this, [&]() {
        helper_->file_view_->saveAnno(helper_->file_view_->currentIndex(), helper_->shape_view_->getShapes());
    });

    connect(helper_->new_polygon_, &QAction::triggered, this, [&]() {
        helper_->central_->addShape("polygon");
    });

    connect(helper_->new_circle_, &QAction::triggered, this, [&]() {
        helper_->central_->addShape("circle");
    });

    connect(helper_->new_ellipse_, &QAction::triggered, this, [&]() {
        helper_->central_->addShape("ellipse");
    });

    connect(helper_->new_rectangle_, &QAction::triggered, this, [&]() {
        helper_->central_->addShape("rectangle");
    });

    connect(helper_->act_edit_, &QAction::triggered, this, [&]() {
        helper_->central_->edit();
    });

    connect(helper_->file_view_, &FileListView::SaveFinished, this, [&](const QString& path) {
        if (!path.isEmpty())
            statusBar()->showMessage(path + "保存成功");
        else
            statusBar()->showMessage("保存失败");
    });

    connect(helper_->act_design_, &QAction::triggered, this, [&]() {
        if (!designer_)
        {
            designer_ = new ProcessDesigner();
            designer_->setWindowFlag(Qt::Window);

            connect(designer_, &ProcessDesigner::Confirmed, this, [=]() {
                const QVariantMap& userdata = designer_->userData();

                QVector<Drawable*> adding = __extract_shapes_from(userdata);
                helper_->central_->addShapes(adding);

                // 提取图片加到新的图层
                for (const auto& key : userdata.keys())
                {
                    if (userdata[key].canConvert<cv::Mat>())
                    {
                        cv::Mat image = userdata[key].value<cv::Mat>();
                        helper_->central_->addLayer(key, image);
                    }
                }

                // 将处理队列的头指针传递出去，用于持久化
                helper_->file_view_->process_.clear();
                for (auto& prc : designer_->handler()->queue_->processes())
                    helper_->file_view_->process_.append(Watcher<XProcess>(prc));
            });

            designer_->show();
            designer_->addScene(helper_->central_->getBackground(), helper_->file_view_->fileName());
        }
        else if (!designer_->isVisible())
        {
            //designer_->reset();
            designer_->show();
            designer_->activateWindow(); // 激活窗口
        }
        else
            designer_->raise();
    });

    editor_ = new VariableEditor(this);
    editor_->setWindowFlag(Qt::Window);

    connect(editor_, &VariableEditor::changedVaraibles, this, [=](const QVariantMap& userdata) {
        helper_->file_view_->setUserData(userdata);
    });

    connect(helper_->act_variables_, &QAction::triggered, this, [&]() {
        editor_->show(); // 提到最前
        editor_->activateWindow(); // 激活窗口
    });

    connect(helper_->file_view_, &FileListView::Loaded, this, [&](const QVector<XProcess*>& process) {
        editor_->parse(helper_->file_view_->getUserData());
        helper_->file_view_->process_.clear();

        if (!designer_)
        {
            designer_ = new ProcessDesigner();
            designer_->setWindowFlag(Qt::Window);

            connect(designer_, &ProcessDesigner::Confirmed, this, [=]() {
                const QVariantMap& userdata = designer_->userData();

                QVector<Drawable*> adding = __extract_shapes_from(userdata);
                helper_->central_->addShapes(adding);

                // 提取图片加到新的图层
                for (const auto& key : userdata.keys())
                {
                    if (userdata[key].canConvert<cv::Mat>())
                    {
                        cv::Mat image = userdata[key].value<cv::Mat>();
                        helper_->central_->addLayer(key, image);
                    }
                }

                // 将处理队列的头指针传递出去，用于持久化
                helper_->file_view_->process_.clear();
                for (auto& prc : designer_->handler()->queue_->processes())
                    helper_->file_view_->process_.append(Watcher<XProcess>(prc));
            });
        }
        else
        {
            designer_->reset(false);
            //helper_->file_view_->process_.clear();
        }

        int i = 0;
        QImage canvas = helper_->central_->getBackground();
        QString title = helper_->file_view_->fileName();

        for (auto& proc : process)
        {
            proc->setName(title + QString(i++, '*'));
            (*proc)["image"] = QVariant::fromValue(utils::QImageToCvMat(canvas));
            designer_->addProc(proc);
        }

        if (i == 0)
            designer_->addScene(canvas, title);
        else
            designer_->start();
    });
}

PixelEditor::~PixelEditor()
{
    delete helper_;
}

void PixelEditor::setScene(const QImage& image, const QString& title)
{
    helper_->main_dock_->setWindowTitle(title);
    helper_->central_->setBackground(image);
}

void PixelEditor::handleShortcut(const QString& action)
{
    if (action == "prev")
    {
        helper_->file_view_->movePrev();
    }
    else if (action == "next")
    {
        helper_->file_view_->moveNext();
    }
}
