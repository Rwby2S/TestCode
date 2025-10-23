#include "ShapePropertyEditor.h"
#include <QHBoxLayout>
#include <QPushButton>

#include "Drawable.h"
#include "ProcessDesigner.h"
#include "utils/imgconvert.h"
#include "utils/blobs.h"

ShapePropertyEditor::ShapePropertyEditor(QWidget* parent) :
    QDialog(parent)
{
    setWindowTitle("形状属性编辑");
    resize(600, 400);

    // 左侧视图
    boxView_ = new SceneView(this);
    boxView_->setClearEvt(true);

    // 右侧控制器 + 按钮
    controller_ = new ObjectController(this);
    QPushButton* applyButton = new QPushButton("应用", this);
    QPushButton* restoreButton = new QPushButton("恢复", this);

    // 右侧垂直布局
    QVBoxLayout* rightLayout = new QVBoxLayout;
    rightLayout->addWidget(controller_);

    // 按钮区域
    QHBoxLayout* buttonLayout = new QHBoxLayout;
    buttonLayout->addWidget(applyButton);
    buttonLayout->addWidget(restoreButton);
    rightLayout->addLayout(buttonLayout);

    // 主布局
    QHBoxLayout* mainLayout = new QHBoxLayout(this);
    mainLayout->addWidget(boxView_);
    mainLayout->addLayout(rightLayout);
    setLayout(mainLayout);

    connect(applyButton, &QPushButton::clicked, this, &ShapePropertyEditor::apply);
    connect(restoreButton, &QPushButton::clicked, this, &ShapePropertyEditor::restore);
}

void ShapePropertyEditor::setShape(Drawable* shp)
{
    // 定义裁剪区域（从原图中间裁剪出的区域）
    QRectF region = shp->mapRectToScene(shp->boundingRect());
    int x = region.x();
    int y = region.y();
    int width = region.width();
    int height = region.height();

    QImage cropped = shp->getViewPort()->currentScene().copy(x, y, width, height);
    boxView_->setBackground(cropped);
    controller_->setObject(shp);

    dataset_.push_back(utils::QImageToCvMat(cropped));
    shape_ = shp;
}

#include <opencv2/highgui.hpp>

void ShapePropertyEditor::apply()
{
    cv::Mat input = dataset_.front();
    auto algo = shape_->getAlgorithm().get();

    if (algo)
    {
        QVariantMap params;
        params["image"] = QVariant::fromValue(input);
        algo->setParams(params);
        algo->run();
        QVariantMap returns = algo->getReturn();
        dataset_.append(returns["image"].value<cv::Mat>());
    }

    if (dataset_.size() > 1)
    {
        QImage canvas = utils::cvMatToQImage(dataset_.back());
        boxView_->setBackground(canvas);
    }
}

void ShapePropertyEditor::restore()
{
    if (dataset_.size() > 1)
    {
        dataset_.erase(dataset_.begin() + 1, dataset_.end());
    }

    QImage canvas = utils::cvMatToQImage(dataset_.front());
    boxView_->setBackground(canvas);
}

AlgorithmPropertyEditor::AlgorithmPropertyEditor(QWidget* parent)
{
    setWindowTitle("算法属性编辑");

    // 右侧控制器 + 按钮
    controller_ = new ObjectController(this);
    QPushButton* applyButton = new QPushButton("应用", this);
    QPushButton* restoreButton = new QPushButton("恢复", this);

    // 右侧垂直布局
    QVBoxLayout* mainLayout = new QVBoxLayout;
    mainLayout->addWidget(controller_);

    // 按钮区域
    QHBoxLayout* buttonLayout = new QHBoxLayout;
    buttonLayout->addWidget(applyButton);
    buttonLayout->addWidget(restoreButton);
    mainLayout->addLayout(buttonLayout);

    // 主布局
    setLayout(mainLayout);

    connect(applyButton, &QPushButton::clicked, this, &AlgorithmPropertyEditor::applied);
    connect(restoreButton, &QPushButton::clicked, this, &AlgorithmPropertyEditor::restored);
}

void AlgorithmPropertyEditor::setAlgorithm(MetaPtr<XAlgorithm> algo)
{
    controller_->setObject(algo.get());
    algorithm_ = algo;
}

void AlgorithmPropertyEditor::apply(SceneView* viewer)
{
    cv::Mat input = utils::QImageToCvMat(viewer->currentScene());

    QVariantMap params;
    params["image"] = QVariant::fromValue(input);
    algorithm_->setParams(params);
    algorithm_->run();
    QVariantMap returns = algorithm_->getReturn();

    auto data = returns["shapes"].value<QVariantList>();

    QVector<Drawable*> adding;
    for (const auto& variant : data)
    {
        Drawable* shape = new Drawable("", QColor(144, 144, 144), "polygon");
        shape->setData(Qt::UserRole + 1, true); // 用于删除标记

        const auto& shp = variant.value<ShapeT>();
        for (const auto& pt : shp.get())
        {
            QPointF pos(pt.x, pt.y);
            shape->addPoint(pos);
        }
        adding.append(shape);
    }

    viewer->addShapes(adding);
}

void AlgorithmPropertyEditor::restore(SceneView* viewer) const
{
    for (auto item : viewer->items())
    {
        QGraphicsObject* obj = dynamic_cast<QGraphicsObject*>(item);
        if (obj)
        {
            Drawable* shape = qobject_cast<Drawable*>(obj);
            if (shape && !shape->data(Qt::UserRole + 1).isNull())
            {
                viewer->scene()->removeItem(item);
                shape->deleteLater();
            }
        }
    }
}

void AlgorithmPropertyEditor::apply(const QSet<Drawable*>& shapes)
{
    for (Drawable* shp : shapes)
    {
        // 赋予算法参数
        shp->setAlgorithm(algorithm_.clone(shp));

        // 定义裁剪区域（从原图中间裁剪出的区域）
        QRectF sceneRect = shp->mapRectToScene(shp->boundingRect());
        QRect region = sceneRect.toAlignedRect();
        int x = region.x();
        int y = region.y();
        int width = region.width();
        int height = region.height();

        qInfo() << shp->boundingRect();

        QImage cropped = shp->getViewPort()->currentScene().copy(x, y, width, height);

        qInfo() << cropped.size();
        cv::Mat input = utils::QImageToCvMat(cropped);

        QVariantMap params;
        params["image"] = QVariant::fromValue(input);
        algorithm_->setParams(params);
        algorithm_->run();
        QVariantMap returns = algorithm_->getReturn();

        cv::Mat output = returns["image"].value<cv::Mat>();
        QImage result = utils::cvMatToQImage(output).copy();
        shp->setForeground(result);
    }
}

void AlgorithmPropertyEditor::restore(const QSet<Drawable*>& shapes) const
{
    for (Drawable* shp : shapes)
        shp->setForeground(QImage{});
}