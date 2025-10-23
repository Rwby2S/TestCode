#include "Drawable.h"

#include <QGraphicsSceneEvent>
#include <QPainterPath>
#include <QPolygonF>
#include <QPointF>
#include <QRectF>
#include <QColor>
#include <QVector2D>

#include "SceneView.h"
#include "utils/blobs.h"

template<typename T>
inline T clamp(T value, T low, T high)
{
    return (value < low) ? low : (value > high ? high : value);
}

Draggable::Draggable(QPointF position, const QRectF& region, const QColor& color, int shape, QGraphicsItem* parent) :
    QGraphicsObject(parent), m_Region(region), m_Shape(shape), m_LineColor(color), m_FillColor(color), is_highlighted_(false), m_BlockSignal(false)
{
    setPos(position);
    setFlag(ItemIsMovable); // 允许拖动
    setFlag(ItemIsSelectable); // 允许选中
    setFlag(ItemIgnoresTransformations);
    setFlag(ItemSendsScenePositionChanges); // 发送位置更新
    setAcceptHoverEvents(true);
    setZValue(2);
}

void Draggable::operator<<(Constraint bind)
{
    bindings_.emplace_back(std::move(bind));
}

QRectF Draggable::boundingRect() const
{
    return m_Region;
}

void Draggable::hoverEnterEvent(QGraphicsSceneHoverEvent* event)
{
    m_Shape = P_SQUARE;
    is_highlighted_ = true;
    QGraphicsObject::hoverEnterEvent(event);
}

void Draggable::hoverLeaveEvent(QGraphicsSceneHoverEvent* event)
{
    m_Shape = P_ROUND;
    is_highlighted_ = false;
    QGraphicsObject::hoverLeaveEvent(event);
}

void Draggable::paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget)
{
    QPen pen(m_LineColor);
    pen.setWidth(2);
    painter->setPen(pen);

    if (is_highlighted_ || isSelected())
        painter->setBrush(QBrush(Qt::white));
    else
        painter->setBrush(QBrush(m_FillColor));

    if (m_Shape == P_SQUARE || isSelected())
        painter->drawRect(m_Region); // 绘制方形
    else
        painter->drawEllipse(m_Region); // 绘制圆形
}

QVariant Draggable::itemChange(GraphicsItemChange change, const QVariant& value)
{
    if (change == ItemPositionChange)
    {
        QPointF pos = value.toPointF();

        QGraphicsItem* parentItem = this->parentItem();
        QPointF ppos = parentItem ? parentItem->mapToScene(pos) : pos;

        // 获取视图边界（以场景坐标为单位）
        QRectF sceneBounds = scene()->sceneRect();

        // 限制在 sceneRect 内
        if (!sceneBounds.contains(ppos))
        {
            ppos.setX(clamp(ppos.x(), sceneBounds.left(), sceneBounds.right()));
            ppos.setY(clamp(ppos.y(), sceneBounds.top(), sceneBounds.bottom()));
        }

        pos = parentItem ? parentItem->mapFromScene(ppos) : ppos;

        for (const auto& constraint : bindings_)
            pos = constraint(pos);

        if (!m_BlockSignal)
            emit PositionChanged(pos, pos - this->pos());
        else
            m_BlockSignal = false;

        return pos;
    }
    return QGraphicsItem::itemChange(change, value);
}

QPointF closestPointOnSegment(const QPointF& from, const QPointF& to, const QPointF& pt)
{
    QVector2D AB(to - from);
    QVector2D AP(pt - from);
    double t = QVector2D::dotProduct(AP, AB) / AB.lengthSquared();
    t = qBound(0.0, t, 1.0); // 限制 t 在 [0,1] 之间
    return from + t * (to - from);
}

void Drawable::convert(const QString& shapeType)
{
    if (m_ShapeType == shapeType)
        return;

    if (m_ShapeType == "polygon")
    {
        if (shapeType == "rectangle")
        {
            m_ShapeType = shapeType;
            QRectF rect = boundingRect();

            for (const auto& point : m_ControlPoints)
                point->deleteLater();

            m_ControlPoints.clear();

            addPoint(rect.topLeft());
            addPoint(rect.topRight());
            addPoint(rect.bottomRight());
            addPoint(rect.bottomLeft());
        }
        else if (shapeType == "circle")
        {
            m_ShapeType = shapeType;
            std::vector<cv::Point> contour;

            for (const auto& point : m_ControlPoints)
            {
                point->deleteLater();
                contour.emplace_back(point->x(), point->y());
            }

            ShapeT shp(contour);
            double r = shp.getRadius();
            QPointF center(shp.getCentroid().x, shp.getCentroid().y);
            QPointF edge(center.x() + r, center.y());

            m_ControlPoints.clear();
            addPoint(center);
            addPoint(edge);
        }
        else
            qDebug() << m_ShapeType << "->" << shapeType << "is not implemented";
    }
    else
        qDebug() << m_ShapeType << "->" << shapeType << "is not implemented";

    init();
}

Drawable::Drawable(QString label, QColor lineColor, QString shapeType, QGraphicsItem* parent) :
    QGraphicsObject(parent), m_Label(label), m_LineColor(lineColor), m_FillColor(QColor(68, 68, 68, 100)), m_ShapeType(shapeType)
{
    setAcceptHoverEvents(true);
    setFlag(ItemSendsScenePositionChanges); // 发送位置更新
    setZValue(1);
}

Drawable::~Drawable()
{
    emit aboutToBeDeleted();
}

QRectF Drawable::boundingRect() const
{
    if (m_ShapeType == "polygon" || m_ShapeType == "rectangle")
    {
        QVector<QPointF> pts;
        for (const auto& ctrl : m_ControlPoints)
            pts.append(ctrl->pos());

        QPolygonF polygon(pts);
        return polygon.boundingRect();
    }
    else if (m_ShapeType == "circle" || (m_ShapeType == "ellipse" && size() < 3))
    {
        if (size() < 2)
            return m_ControlPoints.front()->boundingRect();

        QPointF center = m_ControlPoints.front()->pos();
        QPointF p = m_ControlPoints.back()->pos();
        double r = QVector2D(center - p).length();
        return QRectF(center - QPointF(r, r), center + QPointF(r, r));
    }
    else if (m_ShapeType == "ellipse" && size() == 3)
    {
        QPointF center = m_ControlPoints.front()->pos();
        QPointF p1 = m_ControlPoints[1]->pos();
        QPointF p2 = m_ControlPoints[2]->pos();
        double l1 = QVector2D(center - p1).length();
        double l2 = QVector2D(center - p2).length();

        // 计算旋转角度（长轴方向）
        double angle = std::atan2(p1.y() - center.y(), p1.x() - center.x());

        // 计算矩形的四个顶点
        double cosA = std::cos(angle);
        double sinA = std::sin(angle);

        double width = 2 * std::sqrt(l1 * l1 * cosA * cosA + l2 * l2 * sinA * sinA);
        double height = 2 * std::sqrt(l1 * l1 * sinA * sinA + l2 * l2 * cosA * cosA);

        QPointF topLeft(center.x() - width / 2, center.y() - height / 2);
        return QRectF(topLeft, QSizeF(width, height));
    }

    return QRectF{};
}

void Drawable::init() const
{
    if (m_ShapeType == "polygon")
    {
        // do nothing
    }
    else if (m_ShapeType == "rectangle" && size() == 4)
    {
        Draggable* tl = m_ControlPoints[0];
        Draggable* rt = m_ControlPoints[1];
        Draggable* rd = m_ControlPoints[2];
        Draggable* ld = m_ControlPoints[3];

        connect(tl, &Draggable::PositionChanged, this, [this, rt, ld](const QPointF& val, const QPointF& /*diff*/) {
            if (activeControls() <= 1)
            {
                rt->setBlockSignal(true);
                rt->setY(val.y());
                ld->setBlockSignal(true);
                ld->setX(val.x());
            }
            else if (!ld->isSelected() && rt->isSelected())
            {
                ld->setBlockSignal(true);
                ld->setX(val.x());
            }
            else if (!rt->isSelected() && ld->isSelected())
            {
                rt->setBlockSignal(true);
                rt->setY(val.y());
            }
        });

        connect(rt, &Draggable::PositionChanged, this, [this, tl, rd](const QPointF& val, const QPointF& /*diff*/) {
            if (activeControls() <= 1)
            {
                tl->setBlockSignal(true);
                tl->setY(val.y());
                rd->setBlockSignal(true);
                rd->setX(val.x());
            }
            else if (!rd->isSelected() && tl->isSelected())
            {
                rd->setBlockSignal(true);
                rd->setX(val.x());
            }
            else if (!tl->isSelected() && rd->isSelected())
            {
                tl->setBlockSignal(true);
                tl->setY(val.y());
            }
        });

        connect(rd, &Draggable::PositionChanged, this, [this, ld, rt](const QPointF& val, const QPointF& /*diff*/) {
            if (activeControls() <= 1)
            {
                ld->setBlockSignal(true);
                ld->setY(val.y());
                rt->setBlockSignal(true);
                rt->setX(val.x());
            }
            else if (!rt->isSelected() && ld->isSelected())
            {
                rt->setBlockSignal(true);
                rt->setX(val.x());
            }
            else if (!ld->isSelected() && rt->isSelected())
            {
                ld->setBlockSignal(true);
                ld->setY(val.y());
            }
        });

        connect(ld, &Draggable::PositionChanged, this, [this, rd, tl](const QPointF& val, const QPointF& /*diff*/) {
            if (activeControls() <= 1)
            {
                rd->setBlockSignal(true);
                rd->setY(val.y());
                tl->setBlockSignal(true);
                tl->setX(val.x());
            }
            else if (!tl->isSelected() && rd->isSelected())
            {
                tl->setBlockSignal(true);
                tl->setX(val.x());
            }
            else if (!rd->isSelected() && tl->isSelected())
            {
                rd->setBlockSignal(true);
                rd->setY(val.y());
            }
        });
    }
    else if (m_ShapeType == "circle" && size() == 2)
    {
        // do nothing
    }
    else if (m_ShapeType == "ellipse" && size() == 3)
    {
        Draggable* center = m_ControlPoints[0];
        Draggable* p1 = m_ControlPoints[1];
        Draggable* p2 = m_ControlPoints[2];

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
    }
    else
        qDebug() << "不支持的形状交互";
}

void Drawable::hitTest(const QPointF& pos) const
{
    bool highlighting = false;
    for (const auto& ctrl : m_ControlPoints)
    {
        auto box = ctrl->boundingRect().adjusted(-5, -5, 5, 5);
        highlighting |= box.contains(ctrl->mapFromScene(pos));
    }

    for (auto& ctrl : m_ControlPoints)
        ctrl->setIsHighlighted(highlighting & hovering_);
}

void Drawable::hoverEnterEvent(QGraphicsSceneHoverEvent* event)
{
    hovering_ = true;
    hitTest(event->scenePos());
    QGraphicsObject::hoverEnterEvent(event);
}

void Drawable::hoverMoveEvent(QGraphicsSceneHoverEvent* event)
{
    hitTest(event->scenePos());
    QGraphicsObject::hoverMoveEvent(event);
}

void Drawable::hoverLeaveEvent(QGraphicsSceneHoverEvent* event)
{
    hovering_ = false;
    hitTest(event->scenePos());
    QGraphicsObject::hoverLeaveEvent(event);
}

void Drawable::paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget)
{
    if (m_ControlPoints.isEmpty())
        return; // 确保有点可画

    bool selecting = isSelecting();

    QPen pen(m_LineColor);
    // 获取当前的缩放比例
    qreal scaleFactor = painter->worldTransform().m11(); // 假设没有旋转，m11 是水平缩放因子
    // 根据缩放比例调整线宽和绘制内容
    pen.setWidthF(2.0 / scaleFactor); // 这里调整线宽
    painter->setPen(pen);

    QBrush brush;
    if (hovering_ || selecting)
    {
        QColor color = m_LineColor;
        color.setAlpha(100);
        brush = QBrush(color);
    }
    else
        brush = QBrush(m_FillColor);
    painter->setBrush(brush);

    // 使用 QPolygonF 转换点列表并绘制
    QVector<QPointF> pts;
    for (const auto& ctrl : m_ControlPoints)
        if (ctrl->isVisible())
            pts.append(ctrl->pos());

    if (selecting)
    {
        pen.setColor(Qt::white);
        painter->setPen(pen);
    }

    if (m_ShapeType == "polygon" || m_ShapeType == "rectangle")
    {
        QPolygonF polygon(pts);
        painter->drawPolygon(polygon);
    }
    else if ((m_ShapeType == "circle" || m_ShapeType == "ellipse") && size() == 2)
    {
        painter->drawEllipse(boundingRect());
    }
    else if (m_ShapeType == "ellipse" && size() == 3)
    {
        QPointF center = m_ControlPoints.front()->pos();
        QPointF p1 = m_ControlPoints[1]->pos();
        QPointF p2 = m_ControlPoints[2]->pos();
        double l1 = QVector2D(center - p1).length();
        double l2 = QVector2D(center - p2).length();

        // 计算旋转角度（长轴方向）
        double angle = std::atan2(p2.y() - center.y(), p2.x() - center.x());

        // 保存当前 painter 的状态（包含整个 QGraphicsView 的视图变换）
        painter->save();

        // 将坐标系平移到椭圆的中心，并旋转指定角度
        painter->translate(center);
        painter->rotate(angle / M_PI * 180. - 90.);

        // 绘制椭圆，此时椭圆是在新的局部坐标系中绘制的
        painter->drawEllipse(QRectF(-l1, -l2, l1 * 2, l2 * 2));

        // 恢复 painter 的状态，恢复整个视图的变换
        painter->restore();
    }

    if (!hovering_ && !m_Foreground.isNull())
    {
        QPainterPath clipPath;

        if (m_ShapeType == "polygon" || m_ShapeType == "rectangle")
        {
            QPolygonF polygon;
            for (const auto& ctrl : m_ControlPoints)
                if (ctrl->isVisible())
                    polygon << ctrl->pos();
            clipPath.addPolygon(polygon);
        }
        else if ((m_ShapeType == "circle" || m_ShapeType == "ellipse") && size() == 2)
        {
            clipPath.addEllipse(boundingRect());
        }
        else if (m_ShapeType == "ellipse" && size() == 3)
        {
            QPointF center = m_ControlPoints[0]->pos();
            QPointF p1 = m_ControlPoints[1]->pos();
            QPointF p2 = m_ControlPoints[2]->pos();

            double l1 = QVector2D(center - p1).length();
            double l2 = QVector2D(center - p2).length();
            double angle = std::atan2(p2.y() - center.y(), p2.x() - center.x());

            QTransform t;
            t.translate(center.x(), center.y());
            t.rotate(angle * 180.0 / M_PI - 90.0);
            QPainterPath ellipse;
            ellipse.addEllipse(QRectF(-l1, -l2, 2 * l1, 2 * l2));
            clipPath = t.map(ellipse);
        }

        if (!clipPath.isEmpty())
        {
            painter->save();
            painter->setClipPath(clipPath);

            // 显示图像（m_BackgroundImage 的尺寸应与 boundingRect 对应）
            painter->drawImage(boundingRect(), m_Foreground);

            painter->restore();
            return; // 不继续画边框/控制点等
        }
    }
}

QPainterPath Drawable::shape() const
{
    QPainterPath path;
    if (m_ControlPoints.isEmpty())
        return path; // 确保有点可绘制

    if (m_ShapeType == "polygon" || m_ShapeType == "rectangle")
    {
        QVector<QPointF> pts;
        for (const auto& ctrl : m_ControlPoints)
            pts.append(ctrl->pos());

        QPolygonF polygon(pts);
        path.addPolygon(polygon);
    }
    else if (m_ShapeType == "circle")
    {
        path.addEllipse(boundingRect());
    }
    else if (m_ShapeType == "ellipse" && size() == 3)
    {
        QPointF center = m_ControlPoints.front()->pos();
        QPointF p1 = m_ControlPoints[1]->pos();
        QPointF p2 = m_ControlPoints[2]->pos();
        double l1 = QVector2D(center - p1).length();
        double l2 = QVector2D(center - p2).length();

        // 计算旋转角度（长轴方向）
        double angle = std::atan2(p1.y() - center.y(), p1.x() - center.x());

        // 计算矩形的四个顶点
        double cosA = std::cos(angle);
        double sinA = std::sin(angle);

        QPointF v1 = center + QPointF(l1 * cosA - l2 * sinA, l1 * sinA + l2 * cosA);
        QPointF v2 = center + QPointF(l1 * cosA + l2 * sinA, l1 * sinA - l2 * cosA);
        QPointF v3 = center + QPointF(-l1 * cosA + l2 * sinA, -l1 * sinA - l2 * cosA);
        QPointF v4 = center + QPointF(-l1 * cosA - l2 * sinA, -l1 * sinA + l2 * cosA);

        QPolygonF polygon;
        polygon << v1 << v2 << v3 << v4;
        path.addPolygon(polygon);
    }

    QPainterPathStroker stroker;
    stroker.setWidth(5);
    return stroker.createStroke(path).united(path);
}

void Drawable::mousePressEvent(QGraphicsSceneMouseEvent* event)
{
    if (isSelecting() && shape().contains(event->pos()))
    {
        for (auto& ctrl : m_ControlPoints)
            ctrl->setFlag(ItemIsMovable, false);

        setFlag(ItemIsMovable);
    }

    QGraphicsObject::mousePressEvent(event);
}

void Drawable::mouseReleaseEvent(QGraphicsSceneMouseEvent* event)
{
    for (auto& ctrl : m_ControlPoints)
        ctrl->setFlag(ItemIsMovable, true);

    setFlag(ItemIsMovable, false);
    QGraphicsObject::mouseReleaseEvent(event);
}

void Drawable::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event)
{
    if (m_ShapeType == "polygon")
    {
        QPointF clickPos = event->pos();
        int index = -1;
        double minDist = std::numeric_limits<double>::max();
        QPointF insertPoint;

        // 遍历所有边，找到最近的边
        int psize = m_ControlPoints.size();
        for (int i = 0; i < psize; i++)
        {
            QPointF p1 = m_ControlPoints[i]->pos();
            QPointF p2 = m_ControlPoints[(i + 1) % psize]->pos(); // 循环首尾相连

            // 计算点到线段的最短距离
            QPointF projected = closestPointOnSegment(p1, p2, clickPos);

            double dist = 0.;
            if (m_ViewPort)
            {
                QPoint viewClickPos = m_ViewPort->mapFromScene(clickPos); // 转为视图坐标
                QPoint viewProjected = m_ViewPort->mapFromScene(projected); // 同样转为视图坐标
                dist = QLineF(viewClickPos, viewProjected).length();
            }
            else
                dist = QLineF(clickPos, projected).length();

            if (dist < minDist)
            {
                minDist = dist;
                index = i + 1; // 插入到 i 之后
                insertPoint = projected;
            }
        }

        // 插入新的控制点
        if (minDist < 5 && index != -1)
        {
            auto point = new Draggable(insertPoint, QRectF(-5, -5, 10, 10), m_LineColor, Draggable::P_ROUND, this);
            m_ControlPoints.insert(index, point);
            prepareGeometryChange();
            update(); // 重新绘制
        }
        else
            setIsSelecting(true);
    }
    else
        setIsSelecting(true);

    QGraphicsObject::mouseDoubleClickEvent(event);
}

QVariant Drawable::itemChange(GraphicsItemChange change, const QVariant& value)
{
    if (change == ItemPositionChange)
    {
        QPointF pos = value.toPointF();

        // 图元的场景中的实际占用范围（注意是未来位置）
        QRectF futureBounds = boundingRect().translated(pos);
        QRectF sceneBounds = scene()->sceneRect();

        //qDebug() << "TEST";

        // 限制 X 轴移动
        if (futureBounds.left() < sceneBounds.left())
            pos.setX(pos.x() + (sceneBounds.left() - futureBounds.left()));
        if (futureBounds.right() > sceneBounds.right())
            pos.setX(pos.x() - (futureBounds.right() - sceneBounds.right()));

        // 限制 Y 轴移动
        if (futureBounds.top() < sceneBounds.top())
            pos.setY(pos.y() + (sceneBounds.top() - futureBounds.top()));
        if (futureBounds.bottom() > sceneBounds.bottom())
            pos.setY(pos.y() - (futureBounds.bottom() - sceneBounds.bottom()));

        qDebug() << "pos" << pos;

        return pos;
    }

    return QGraphicsItem::itemChange(change, value);
}