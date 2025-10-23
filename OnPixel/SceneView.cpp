#include "SceneView.h"

#include <QApplication>
#include <QMenu>
#include <QLabel>
#include <QGraphicsPixmapItem>
#include <QOpenGLWidget>
#include <QWheelEvent>
#include <QScrollBar>
#include <QListWidget>

#include "Drawable.h"
#include "ShapePropertyEditor.h"
#include "utils/imgconvert.h"

static QQueue<QObject*> pool;
static QQueue<QMetaObject::Connection> links;

SceneView::SceneView(QWidget* parent) :
    QGraphicsView(parent), mode_(EDIT), m_PixelSize(1.)
{
    m_ClearEvt = true;
    setDragMode(RubberBandDrag);

    // 创建场景
    auto scene = new QGraphicsScene(this);
    scene->setItemIndexMethod(QGraphicsScene::NoIndex);
    setScene(scene);

    QSurfaceFormat format;
    format.setSamples(8); // 设置 8x MSAA，提升抗锯齿效果
    QSurfaceFormat::setDefaultFormat(format);
    setViewport(new QOpenGLWidget());
    // 启用抗锯齿和平滑缩放
    setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    // 启用滚轮缩放
    setTransformationAnchor(AnchorUnderMouse);
    // 设置重绘策略
    setCacheMode(CacheBackground);
    setViewportUpdateMode(FullViewportUpdate);
    // 信号槽连接
    connect(this, &SceneView::changedBackground, this, &SceneView::OnBackgroundChanged);
    connect(scene, &QGraphicsScene::selectionChanged, this, &SceneView::OnSelectionChanged);

    // 初始化标签
    hoverLabel_ = new QLabel(this);
    hoverLabel_->setStyleSheet("background-color: rgba(0, 0, 0, 150); color: white; padding: 2px; border-radius: 4px;");
    hoverLabel_->setText("Position: (0, 0) Pixel: N/A");
    hoverLabel_->adjustSize(); // 根据内容设置大小
    hoverLabel_->setVisible(true); // 设置可见
    hoverLabel_->move(10, 10); // 设置标签位置

    // 创建图层面板
    layers_ = new QListWidget(this);
    layers_->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents);
    layers_->setContentsMargins(0, 0, 0, 0);
    layers_->setSpacing(0);

    // 半透明样式
    // 设置样式：有分界线
    layers_->setStyleSheet(R"(
        QListWidget {
            background: rgba(0, 0, 0, 150);
            color: white;
            padding: 2px;
            border-radius: 4px;
            font-size: 12px; 
        }
        QListWidget::item {
            border-bottom: 1px solid gray; 
            padding: 3px;
        }
        QListWidget::item:selected {
            background: rgba(100, 100, 255, 100);
        }
    )");

    layers_->hide();
}

SceneView::~SceneView()
{
    if (scene())
    {
        disconnect(scene(), &QGraphicsScene::selectionChanged, this, &SceneView::OnSelectionChanged);
        selection_.clear();
    }
}

void SceneView::OnBackgroundChanged(const QImage& canvas)
{
    if (canvas.isNull())
        return;

    // 清空旧的图像或图层
    if (m_ClearEvt)
    {
        scene()->clear();
        manager_.clear();
        layers_->clear();
        layers_->hide();
        selection_.clear();
    }

    auto pixmap = new QGraphicsPixmapItem(QPixmap::fromImage(canvas));
    pixmap->setFlag(QGraphicsItem::ItemIsSelectable, false);
    pixmap->setZValue(-1);
    scene()->addItem(pixmap);
    // 设置场景的边界，允许视图超出图像边界进行拖动
    auto mainRect = pixmap->boundingRect();
    scene()->setSceneRect(mainRect);
    // 将视图中心设置在新加载的图像中心
    fitInView(pixmap, Qt::KeepAspectRatio);
}

void SceneView::OnSelectionChanged()
{
    scene()->blockSignals(true);

    QHash<Drawable*, int> child;
    for (auto* item : scene()->selectedItems())
        if (auto* parent = item->parentItem())
        {
            QGraphicsObject* obj = dynamic_cast<QGraphicsObject*>(parent);
            if (auto* shape = qobject_cast<Drawable*>(obj))
                child[shape]++;
        }

    QSet<Drawable*> selecting;
    for (auto shape : child.keys())
    {
        if (child[shape] == shape->size())
        {
            if (shape->isSelecting())
                selecting.insert(shape);
        }
    }

    auto selected = selecting - selection_;
    auto unselected = selection_ - selecting;
    selection_ = std::move(selecting);
    qDebug() << "selection:" << selection_.size();

    scene()->blockSignals(false);
    if (!selected.empty() || !unselected.empty())
        emit SelectionChanged(selected, unselected);
}

void SceneView::setBackground(const QImage& canvas)
{
    if (&m_Background != &canvas)
    {
        m_Background = canvas;
        emit changedBackground(canvas);
    }
}

void SceneView::setBackground(const cv::Mat& image)
{
    m_Background = utils::cvMatToQImage(image);
    emit changedBackground(m_Background);
}

void SceneView::addLayer(const QString& title, const QImage& canvas)
{
    auto pixmap = new QGraphicsPixmapItem(QPixmap::fromImage(canvas));
    pixmap->setFlag(QGraphicsItem::ItemIsSelectable, false);
    pixmap->setZValue(-1);

    if (manager_.contains(title))
    {
        // 先移除旧的 item
        QGraphicsPixmapItem* oldItem = manager_[title];

        if (oldItem && oldItem->scene())
        {
            // 在场景中 → 直接更新像素
            oldItem->setPixmap(QPixmap::fromImage(canvas));
        }
        else
        {
            // 不在场景中 → 删除旧对象，重新加
            delete oldItem;
            scene()->addItem(pixmap);
            manager_[title] = pixmap;
        }

        for (int i = 0; i < layers_->count(); ++i)
        {
            QListWidgetItem* item = layers_->item(i);
            if (item->text() == title)
                item->setCheckState(Qt::Checked);
        }
    }
    else
    {
        scene()->addItem(pixmap);
        manager_[title] = pixmap;
        QListWidgetItem* item = new QListWidgetItem(title, layers_);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable | Qt::ItemIsEnabled);
        item->setCheckState(Qt::Checked); // 默认勾选，表示显示

        connect(layers_, &QListWidget::itemChanged, this, [this](QListWidgetItem* item) {
            QString title = item->text();
            if (!manager_.contains(title))
                return;
            manager_[title]->setVisible(item->checkState() == Qt::Checked);
        });

        int rowCount = layers_->count();
        int rowHeight = layers_->sizeHintForRow(0); // 假设每行高度一致
        int frame = 2 * layers_->frameWidth(); // 边框宽度
        int h = rowHeight * rowCount + frame;

        layers_->setFixedHeight(h); // 调整控件高度
        layers_->show();
    }
}

void SceneView::addLayer(const QString& title, const cv::Mat& image)
{
    addLayer(title, utils::cvMatToQImage(image));
}

QImage SceneView::currentScene() const
{
    QImage current = m_Background;

    for (int i = layers_->count() - 1; i >= 0; i--)
    {
        QListWidgetItem* item = layers_->item(i);
        if (manager_[item->text()]->isVisible())
        {
            QPixmap pixmap = manager_[item->text()]->pixmap();
            current = pixmap.toImage();
            break;
        }
    }

    return current;
}

void SceneView::addShape(const QString& shapeType)
{
    if (shapeType == "circle")
    {
        qDebug() << "创建圆形";
        setCursor(Qt::CrossCursor);
        mode_ = ADD_CIRCLE;
    }
    else if (shapeType == "ellipse")
    {
        qDebug() << "创建椭圆";
        setCursor(Qt::CrossCursor);
        mode_ = ADD_ELLIPSE;
    }
    else if (shapeType == "rectangle")
    {
        qDebug() << "创建矩形";
        setCursor(Qt::CrossCursor);
        mode_ = ADD_RECTANGLE;
    }
    else if (shapeType == "polygon")
    {
        qDebug() << "创建多边形";
        setCursor(Qt::CrossCursor);
        mode_ = ADD_POLYGON;
    }
    else
    {
        qDebug() << "未知形状：" << shapeType;
    }
}

void SceneView::addShape(Drawable* shape)
{
    shape->setViewPort(this);
    scene()->addItem(shape);
    emit ShapeAdded(shape);
}

void SceneView::addShapes(const QVector<Drawable*>& shapes)
{
    if (shapes.empty())
        return;

    for (auto shape : shapes)
    {
        shape->setViewPort(this);
        scene()->addItem(shape);
    }
    emit ShapesAdded(shapes);
}

void SceneView::edit()
{
    pool.clear();
    setCursor(Qt::ArrowCursor);
    mode_ = EDIT;
}

void SceneView::mousePressEvent(QMouseEvent* event)
{
    // 找出鼠标点击位置下的图元
    QPointF scenePos = mapToScene(event->pos());
    QGraphicsItem* item = scene()->itemAt(scenePos, QTransform());

    if (item && item->isSelected())
    {
        setDragMode(NoDrag);
    }
    else
    {
        setDragMode(RubberBandDrag);
    }

    if (event->button() == Qt::MiddleButton)
    {
        setDragMode(ScrollHandDrag);
    }
    else if ((event->modifiers() & Qt::ControlModifier) && event->button() == Qt::LeftButton)
    {
        setDragMode(ScrollHandDrag);
    }
    else if (mode_ == ADD_POLYGON)
    {
        QPointF position = mapToScene(event->pos());
        if (!scene()->sceneRect().contains(position))
            return;

        if (pool.isEmpty())
        {
            Drawable* polygon = new Drawable("", QColor(0, 255, 0), "polygon");
            polygon->setViewPort(this);

            scene()->addItem(polygon);
            pool.append(polygon);
            Draggable* start = polygon->addPoint(position);
            start->setAcceptHoverEvents(false);
            pool.append(start);
        }
        else
        {
            Draggable* point = qobject_cast<Draggable*>(pool.last());
            Drawable* polygon = qobject_cast<Drawable*>(pool.front());

            if (point && !point->isVisible())
            {
                polygon->delPoint();
                polygon->front()->setRegion(QRectF(-5, -5, 10, 10));
                polygon->front()->setAcceptHoverEvents(true);
                pool.clear();
                mode_ = ADD_POLYGON;
                emit ShapeAdded(polygon);
                QGraphicsView::mousePressEvent(event);
                return;
            }

            polygon->addPoint(position);
            pool.append(polygon->back());
        }
    }
    else if (mode_ == ADD_RECTANGLE)
    {
        QPointF position = mapToScene(event->pos());
        if (!scene()->sceneRect().contains(position))
            return;

        if (pool.isEmpty())
        {
            Drawable* rectangle = new Drawable("", QColor(0, 255, 0), "rectangle");
            rectangle->setViewPort(this);

            rectangle->addPoint(position);
            scene()->addItem(rectangle);
            pool.append(rectangle);
            pool.append(rectangle->front());
        }
        else
        {
            Drawable* rectangle = qobject_cast<Drawable*>(pool.front());
            Draggable* point = qobject_cast<Draggable*>(pool.last());
            if (point)
            {
                pool.clear();
                mode_ = ADD_RECTANGLE;
                emit ShapeAdded(rectangle);
                QGraphicsView::mousePressEvent(event);
                return;
            }
        }
    }
    else if (mode_ == ADD_CIRCLE)
    {
        QPointF position = mapToScene(event->pos());
        if (!scene()->sceneRect().contains(position))
            return;

        if (pool.isEmpty())
        {
            Drawable* circle = new Drawable("", QColor(0, 255, 0), "circle");
            circle->setViewPort(this);

            scene()->addItem(circle);
            pool.append(circle);
            Draggable* center = circle->addPoint(position);
            center->setAcceptHoverEvents(false);
            pool.append(center);
        }
        else
        {
            Drawable* circle = qobject_cast<Drawable*>(pool.front());
            Draggable* center = qobject_cast<Draggable*>(pool.at(1));
            if (center)
                center->setAcceptHoverEvents(true);

            pool.clear();
            mode_ = ADD_CIRCLE;
            emit ShapeAdded(circle);
            QGraphicsView::mousePressEvent(event);
            return;
        }
    }
    else if (mode_ == ADD_ELLIPSE)
    {
        QPointF position = mapToScene(event->pos());
        if (!scene()->sceneRect().contains(position))
            return;

        if (pool.isEmpty())
        {
            Drawable* ellipse = new Drawable("", QColor(0, 255, 0), "ellipse");
            ellipse->setViewPort(this);

            scene()->addItem(ellipse);
            pool.append(ellipse);
            Draggable* center = ellipse->addPoint(position);
            center->setAcceptHoverEvents(false);
            pool.append(center);
        }
        else
        {
            Draggable* center = qobject_cast<Draggable*>(pool.at(1));
            if (center)
                center->setAcceptHoverEvents(true);

            // 重建响应
            Drawable* ellipse = qobject_cast<Drawable*>(pool.front());
            Draggable* p1 = ellipse->getControlPoints().at(1);
            Draggable* p2 = ellipse->getControlPoints().at(2);

            connect(p1, &Draggable::PositionChanged, this, [p2, center](const QPointF& val, const QPointF& /*diff*/) {
                p2->setBlockSignal(true);
                QVector2D norm = QVector2D(val - center->pos()).normalized();
                QVector2D offset = QVector2D(p2->pos() - center->pos()).length() * norm;
                p2->setPos(center->pos() + QPointF(offset.y(), -offset.x()));
            });

            connect(p2, &Draggable::PositionChanged, this, [p1, center](const QPointF& val, const QPointF& /*diff*/) {
                p1->setBlockSignal(true);
                QVector2D norm = QVector2D(val - center->pos()).normalized();
                QVector2D offset = QVector2D(p1->pos() - center->pos()).length() * norm;
                p1->setPos(center->pos() + QPointF(-offset.y(), offset.x()));
            });

            connect(center, &Draggable::PositionChanged, this, [p1, p2, center](const QPointF& val, const QPointF& diff) {
                p1->setBlockSignal(true);
                p2->setBlockSignal(true);
                p1->setPos(p1->pos() + diff);
                p2->setPos(p2->pos() + diff);
            });

            // 清空临时控件队列
            pool.clear();
            // 清空临时信号槽
            for (auto& link : links)
                disconnect(link);

            mode_ = ADD_ELLIPSE;
            emit ShapeAdded(ellipse);
            QGraphicsView::mousePressEvent(event);
            return;
        }
    }
    else if (mode_ == EDIT)
    {
        if (event->modifiers() & Qt::ControlModifier)
        {
            // Ctrl 被按住，执行多选逻辑
            // Nothing to do
        }
    }

    QGraphicsView::mousePressEvent(event);
}

void SceneView::mouseMoveEvent(QMouseEvent* event)
{
    mousePos_ = event->pos();

    if (!m_Background.isNull())
    {
        QPointF scenePos = mapToScene(event->pos());
        int x = static_cast<int>(scenePos.x());
        int y = static_cast<int>(scenePos.y());

        QString pixelText = "N/A";

        if (m_Background.valid(x, y))
        {
            QColor color = m_Background.pixelColor(x, y);
            if (m_Background.format() == QImage::Format_Grayscale8)
                pixelText = QString("Gray:%1").arg(color.red()); // R=G=B
            else if (m_Background.hasAlphaChannel())
                pixelText = QString("(%1,%2,%3,%4)").arg(color.red()).arg(color.green()).arg(color.blue()).arg(color.alpha());
            else
                pixelText = QString("(%1,%2,%3)").arg(color.red()).arg(color.green()).arg(color.blue());
        }

        QString posText = "";
        QRect rubberBand = this->rubberBandRect(); // 视图坐标的选框
        if (!rubberBand.isNull())
            posText = QString("(%1,%2,%3x%4)").arg(rubberBand.x()).arg(rubberBand.y()).arg(rubberBand.width()).arg(rubberBand.height());
        else
            posText = QString("(%1,%2)").arg(x).arg(y);

        hoverLabel_->setText(QString("Position:%1 Pixel:%2").arg(posText).arg(pixelText));
        hoverLabel_->adjustSize();
    }

    viewport()->update(); // 重绘 viewport

    if (mode_ == ADD_POLYGON)
    {
        if (!pool.isEmpty())
        {
            QPointF position = mapToScene(event->pos());

            Draggable* point = qobject_cast<Draggable*>(pool.last());
            Drawable* polygon = qobject_cast<Drawable*>(pool.front());

            if (point && pool.size() == 2)
                pool.push_back(polygon->addPoint(position));
            else if (point && pool.size() >= 3)
            {
                point->setPos(position);
                QPoint viewPos = mapFromScene(position); // 场景坐标 -> 视图像素坐标
                QPoint viewStart = mapFromScene(polygon->front()->pos());

                float dist = QVector2D(viewPos - viewStart).length();
                if (dist <= 5)
                {
                    point->setVisible(false);
                    polygon->front()->setRegion(QRectF(-15, -15, 30, 30));
                    polygon->front()->setShape(Draggable::P_ROUND);
                }
                else
                {
                    point->setVisible(true);
                    polygon->front()->setRegion(QRectF(-5, -5, 10, 10));
                }
            }
        }
    }
    else if (mode_ == ADD_RECTANGLE)
    {
        if (!pool.isEmpty())
        {
            QPointF position = mapToScene(event->pos());

            Draggable* point = qobject_cast<Draggable*>(pool.last());
            if (point && pool.size() == 2)
            {
                Drawable* rectangle = qobject_cast<Drawable*>(pool.front());
                QPointF rightTop = QPointF(position.x(), point->pos().y());
                QPointF leftDown = QPointF(point->pos().x(), position.y());
                Draggable* rt = rectangle->addPoint(rightTop);
                Draggable* rd = rectangle->addPoint(position);
                Draggable* ld = rectangle->addPoint(leftDown);

                // 设置回调
                rectangle->init();

                pool.append(rd);
            }
            else if (point && pool.size() == 3)
                point->setPos(position);
        }
    }
    else if (mode_ == ADD_CIRCLE)
    {
        if (!pool.isEmpty())
        {
            QPointF position = mapToScene(event->pos());

            Draggable* point = qobject_cast<Draggable*>(pool.last());
            if (point && pool.size() == 2)
            {
                Drawable* circle = qobject_cast<Drawable*>(pool.front());
                pool.push_back(circle->addPoint(position));
            }
            else if (point && pool.size() == 3)
                point->setPos(position);
        }
    }
    else if (mode_ == ADD_ELLIPSE)
    {
        if (!pool.isEmpty())
        {
            QPointF position = mapToScene(event->pos());

            Draggable* point = qobject_cast<Draggable*>(pool.last());
            if (point && pool.size() == 2)
            {
                Draggable*& center = point;

                Drawable* ellipse = qobject_cast<Drawable*>(pool.front());
                Draggable* edge = ellipse->addPoint(position);
                pool.push_back(edge);

                QVector2D offset(position - center->pos());
                QPointF pos = center->pos() + QPointF(offset.y(), -offset.x());
                Draggable* handler = ellipse->addPoint(pos);

                QMetaObject::Connection on_circle = connect(edge, &Draggable::PositionChanged, this, [handler, center](const QPointF& val) {
                    QVector2D offset(val - center->pos());
                    handler->setPos(center->pos() + QPointF(offset.y(), -offset.x()));
                });

                links.push_back(on_circle);
            }
            else if (point && pool.size() == 3)
                point->setPos(position);
        }
    }

    QGraphicsView::mouseMoveEvent(event);
}

void SceneView::mouseReleaseEvent(QMouseEvent* event)
{
    QGraphicsView::mouseReleaseEvent(event);
    setDragMode(NoDrag);
}

void SceneView::wheelEvent(QWheelEvent* event)
{
    // 获取当前的按键状态
    Qt::KeyboardModifiers modifiers = event->modifiers();

    // 计算滚轮的增量
    int delta = event->angleDelta().y();

    // 按住 Ctrl 键时横向平移
    if (modifiers & Qt::ControlModifier)
    {
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - delta / 2);
    }
    // 按住 Shift 键时纵向平移
    else if (modifiers & Qt::ShiftModifier)
    {
        verticalScrollBar()->setValue(verticalScrollBar()->value() - delta / 2);
    }
    else
    {
        double factor = 1.15;
        // 默认滚动，使用鼠标滚轮做缩放
        if (delta > 0)
        {
            scale(factor, factor); // 放大
        }
        else
        {
            scale(1.0 / factor, 1.0 / factor); // 缩小
        }
    }
}

void SceneView::keyPressEvent(QKeyEvent* event)
{
    auto items = scene()->selectedItems();

    if (event->key() == Qt::Key_Backspace)
    {
        scene()->blockSignals(true);
        for (QGraphicsItem* item : items)
        {
            auto* parent = dynamic_cast<QGraphicsObject*>(item->parentItem());
            auto* shape = qobject_cast<Drawable*>(parent);

            if (!shape)
                continue;

            if (selection_.contains(shape))
                continue; // 整体已经处理，无需单独处理控制点

            auto* object = dynamic_cast<QGraphicsObject*>(item);

            // 控制点所在的 shape 没有被整体选中，单独处理
            if (shape->delPoint(qobject_cast<Draggable*>(object)))
            {
                scene()->removeItem(item);
                object->deleteLater();
            }
        }

        // 然后统一处理整体选中的 shape：
        auto deleted = selection_;
        for (Drawable* shape : deleted)
        {
            scene()->removeItem(shape);
            shape->deleteLater();
        }

        selection_.clear();
        scene()->blockSignals(false);
    }
    else if ((event->modifiers() & Qt::ControlModifier) && event->key() == Qt::Key_A)
    {
        // Ctrl + A：全选
        scene()->blockSignals(true);
        scene()->clearSelection(); // 先清空已有选择

        for (QGraphicsItem* item : scene()->items())
            if (item->flags() & QGraphicsItem::ItemIsSelectable)
                item->setSelected(true);

        // 重新构建 selection_（如果你有用到它）
        QSet<Drawable*> selecting;
        for (QGraphicsItem* item : scene()->items())
            if (auto* obj = dynamic_cast<QGraphicsObject*>(item))
                if (auto* shape = qobject_cast<Drawable*>(obj))
                    selecting << shape;

        auto selected = selecting - selection_;
        auto unselected = selection_ - selecting;
        selection_ = std::move(selecting);

        qDebug() << "selection:" << selection_.size();

        scene()->blockSignals(false);
        if (!selected.empty() || !unselected.empty())
            emit SelectionChanged(selected, unselected);
    }

    QGraphicsView::keyPressEvent(event);
}

void SceneView::keyReleaseEvent(QKeyEvent* event)
{
    QGraphicsView::keyReleaseEvent(event);
}

void SceneView::resizeEvent(QResizeEvent* event)
{
    if (size() != lastSize_ && scene() && !scene()->items().isEmpty())
    {
        resetTransform(); // 推荐：防止旧的缩放影响
        fitInView(scene()->itemsBoundingRect(), Qt::KeepAspectRatio);
        lastSize_ = size();
    }
    QGraphicsView::resizeEvent(event);

    // 右上角：x = view 宽度 - 控件宽度 - 边距
    int x = width() - layers_->width() - 20;
    int y = 10;
    layers_->move(x, y);
}

void SceneView::contextMenuEvent(QContextMenuEvent* event)
{
    if (mode_ != EDIT)
        return;

    QMenu menu(this);

    QAction* copyAction = menu.addAction("复制");
    QAction* pasteAction = menu.addAction("粘贴");
    menu.addSeparator();
    QAction* restoreAction = menu.addAction("恢复");

    // 添加 “设置算法” 子菜单
    QMap<QAction*, QString> actionToAlgorithm;
    QMenu* algoMenu = menu.addMenu("设置算法");
    for (const QString& name : MetaPtr<XAlgorithm>::keys())
    {
        QAction* action = algoMenu->addAction(name);
        actionToAlgorithm[action] = name;
    }

    // 添加 “形状转换” 子菜单
    QMap<QAction*, QString> actionToConvert;
    QMenu* convertMenu = menu.addMenu("形状转换");
    for (const QString& name : QStringList{ "rectangle", "polygon", "circle", "ellipse" })
    {
        QAction* action = convertMenu->addAction(name);
        actionToConvert[action] = name;
    }

    QAction* selectedAction = menu.exec(event->globalPos());
    scene()->blockSignals(true);
    setUpdatesEnabled(false);

    if (selectedAction == copyAction)
    {
        // 清除之前的拷贝数据
        copied_.clear();
        for (Drawable* shape : selection_)
            copied_.push_back(shape);
    }
    else if (selectedAction == pasteAction)
    {
        auto end = std::remove_if(copied_.begin(), copied_.end(), [](const QPointer<Drawable>& ptr) { return ptr.isNull(); });
        copied_.erase(end, copied_.end());

        QPointF centroid(0, 0);
        for (QGraphicsItem* item : copied_)
            centroid += item->sceneBoundingRect().center();
        centroid = centroid / copied_.size();

        QPoint viewPos = event->pos(); // 视图坐标
        QPointF scenePos = mapToScene(viewPos); // 转换为场景坐标
        QPointF offset = scenePos - centroid;

        for (const auto& item : copied_)
        {
            Drawable* shape = new Drawable(
                item->getLabel(),
                item->getLineColor(),
                item->getShapeType());

            shape->setAlgorithm(item->getAlgorithm().clone(shape));

            // 添加控制点
            for (const auto& pt : item->getControlPoints())
                shape->addPoint(pt->scenePos() + offset);

            shape->init();
            shape->setViewPort(this);
            scene()->addItem(shape);

            emit ShapeAdded(shape);
        }
    }
    else if (selectedAction == restoreAction)
    {
        for (Drawable* shp : selection_)
            shp->setForeground(QImage{});
    }
    else if (selectedAction && actionToAlgorithm.contains(selectedAction))
    {
        QString key = actionToAlgorithm[selectedAction];

        AlgorithmPropertyEditor* editor = new AlgorithmPropertyEditor(this);
        auto algo = MetaPtr<XAlgorithm>::Create(key, editor);

        connect(editor, &AlgorithmPropertyEditor::applied, this, [editor, this](bool) {
            editor->apply(selection_);
        });

        connect(editor, &AlgorithmPropertyEditor::restored, this, [editor, this](bool) {
            editor->restore(selection_);
        });

        editor->setAlgorithm(algo);
        editor->show();

        connect(this, &SceneView::SelectionChanged, this, [editor](const QSet<Drawable*>&, const QSet<Drawable*>&) {
            editor->close();
        });
    }

    else if (selectedAction && actionToConvert.contains(selectedAction))
    {
        QString key = actionToConvert[selectedAction];
        scene()->clearSelection();

        QElapsedTimer timer;
        timer.start();

        for (Drawable* shape : selection_)
            shape->convert(key);

        qint64 elapsed = timer.elapsed(); // 毫秒
        qDebug() << "convert() took" << elapsed << "ms";
    }

    scene()->blockSignals(false);
    setUpdatesEnabled(true);
}
