#pragma once

#include <QGraphicsObject>

#include "Common.h"
#include "SceneView.h"
#include "XAlgorithm.h"

class SceneView;

class Draggable : public QGraphicsObject
{
    Q_OBJECT
    DEF_SIGNED_PROPERTY(QColor, LineColor)
    DEF_SIGNED_PROPERTY(QColor, FillColor)
    DEF_PROPERTY(int, Shape)
    DEF_PROPERTY(QRectF, Region)
    DEF_PROPERTY(bool, BlockSignal)

public: // setter/getter
    bool IsHighlighted() const
    {
        return is_highlighted_;
    }

    void setIsHighlighted(bool val)
    {
        if (val != is_highlighted_)
        {
            is_highlighted_ = val;
            update();
        }
    }

public:
    using Constraint = std::function<QPointF(QPointF)>;

    enum
    {
        P_SQUARE,
        P_ROUND
    };

    Draggable(QPointF position, const QRectF& region = QRectF(-5, -5, 10, 10), const QColor& color = QColor(0, 255, 0), int shape = P_ROUND, QGraphicsItem* parent = nullptr);

    // 添加约束函数
    void operator<<(Constraint bind);

    // 解除所有约束
    void clear() { bindings_.clear(); }

    QRectF boundingRect() const override;
    void hoverEnterEvent(QGraphicsSceneHoverEvent* event) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent* event) override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;

Q_SIGNALS:
    void PositionChanged(const QPointF& val, const QPointF& diff);

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;

private:
    bool is_highlighted_;
    std::vector<Constraint> bindings_;
};


class Drawable : public QGraphicsObject
{
    Q_OBJECT

    DEF_SIGNED_PROPERTY(QString, Label)
    DEF_PROPERTY(QString, ShapeType)
    DEF_SIGNED_PROPERTY(MetaPtr<XAlgorithm>, Algorithm)
    DEF_SIGNED_PROPERTY_WITHOUT_SETTER(QColor, LineColor)
    DEF_SIGNED_PROPERTY(QColor, FillColor)
    DEF_PROPERTY(QList<Draggable*>, ControlPoints)
    DEF_PROPERTY_WITHOUT_SETTER(SceneView*, ViewPort)
    DEF_PROPERTY_WITHOUT_SETTER(QImage, Foreground)

public: // setter/getter
    void setForeground(const QImage& canvas)
    {
        if (&m_Foreground != &canvas)
        {
            m_Foreground = canvas;
            emit changedForeground(canvas);
            update();
        }
    }

    void setViewPort(SceneView* view)
    {
        if (m_ViewPort != view)
        {
            m_ViewPort = view;
            emit changedViewPort(view);
        }
    }

    void setLineColor(const QColor& color)
    {
        m_LineColor = color;
        emit changedLineColor(color);

        for (const auto& ctrl : m_ControlPoints)
        {
            ctrl->setLineColor(color);
            ctrl->setFillColor(color);
        }

        update();
    }

    inline int size() const
    {
        return m_ControlPoints.size();
    }

    inline Draggable* front()
    {
        return m_ControlPoints.front();
    }

    inline Draggable* back()
    {
        return m_ControlPoints.back();
    }

    inline bool delPoint(Draggable* ctrl)
    {
        if (m_ShapeType == "polygon")
        {
            m_ControlPoints.removeOne(ctrl);
            return true;
        }
        return false;
    }

    inline void delPoint(int idx = -1)
    {
        if (m_ShapeType == "polygon")
        {
            int psize = m_ControlPoints.size();
            m_ControlPoints.removeAt((idx + psize) % psize);
        }
        // do nothing
    }

    inline Draggable* addPoint(const QPointF& pos)
    {
        if (m_ShapeType == "polygon")
        {
            auto point = new Draggable(pos, QRectF(-5, -5, 10, 10), m_LineColor, Draggable::P_ROUND, this);
            m_ControlPoints.append(point);
        }
        else if (m_ShapeType == "rectangle" && size() < 4)
        {
            auto point = new Draggable(pos, QRectF(-5, -5, 10, 10), m_LineColor, Draggable::P_ROUND, this);
            m_ControlPoints.append(point);
        }
        else if (m_ShapeType == "circle" && size() < 2)
        {
            auto point = new Draggable(pos, QRectF(-5, -5, 10, 10), m_LineColor, Draggable::P_ROUND, this);
            m_ControlPoints.append(point);
        }
        else if (m_ShapeType == "ellipse" && size() < 3)
        {
            auto point = new Draggable(pos, QRectF(-5, -5, 10, 10), m_LineColor, Draggable::P_ROUND, this);
            m_ControlPoints.append(point);
        }
        else
            qDebug() << "不支持的形状类型";

        return m_ControlPoints.back();
    }

    inline void fromPoints(const QVector<QPointF>& points)
    {
        for (const auto& pt : points)
            addPoint(pt);
    }

    void setIsSelecting(bool val)
    {
        for (const auto& ctrl : m_ControlPoints)
            ctrl->setSelected(val);
        emit changedSelecting(val);
    }

    bool isSelecting() const
    {
        bool selected = true;
        for (const auto& ctrl : m_ControlPoints)
            selected &= ctrl->isSelected();
        return selected;
    }

    int activeControls() const
    {
        int count = 0;
        for (const auto& ctrl : m_ControlPoints)
            count += ctrl->isSelected();
        return count;
    }

    // 形状转换
    void convert(const QString& shapeType);

public:
    enum HighlightMode
    {
        MOVE_VERTEX,
        NEAR_VERTEX
    };

    Drawable(QString label = "", QColor lineColor = QColor(0, 255, 0), QString shapeType = "polygon", QGraphicsItem* parent = nullptr);
    ~Drawable() override;

    // 初始化形状约束
    void init() const;

    // 拖拽点击碰撞检测
    void hitTest(const QPointF& pos) const;

    QRectF boundingRect() const override;
    void hoverEnterEvent(QGraphicsSceneHoverEvent* event) override;
    void hoverMoveEvent(QGraphicsSceneHoverEvent* event) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent* event) override;

    // 重写 paint 方法来定义不同类型形状的绘制方法
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;

    // 重写 shape() 方法来定义有效的多边形区域
    QPainterPath shape() const override;

    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override;

Q_SIGNALS:
    void changedSelecting(bool val);
    void aboutToBeDeleted();

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;

private:
    bool hovering_;
};
