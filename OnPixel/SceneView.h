#pragma once

#include <QGraphicsView>
#include <QListWidget>

#include "Common.h"
#include "Drawable.h"
#include "utils/labelme.h"

class QLabel;
class Drawable;

class ONPIXEL_EXPORT SceneView : public QGraphicsView
{
    Q_OBJECT
    DEF_PROPERTY_WITHOUT_SETTER(QImage, Background)
    DEF_PROPERTY(bool, ClearEvt)
    DEF_PROPERTY(double, PixelSize)

public:
    enum
    {
        ADD_POLYGON,
        ADD_RECTANGLE,
        ADD_CIRCLE,
        ADD_ELLIPSE,
        EDIT
    };

    SceneView(QWidget* parent = nullptr);
    ~SceneView();

    void setBackground(const QImage& canvas);
    void setBackground(const cv::Mat& image);
    void addLayer(const QString& title, const QImage& canvas);
    void addLayer(const QString& title, const cv::Mat& image);
    QImage currentScene() const;

    void addShape(const QString& shapeType = "polygon");
    void addShape(Drawable* shape);
    void addShapes(const QVector<Drawable*>& shapes);
    void edit();

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;

signals:
    void ShapeAdded(Drawable* shape);
    void ShapesAdded(const QVector<Drawable*>& shapes);
    void SelectionChanged(const QSet<Drawable*>& selected, const QSet<Drawable*>& deselected);

public slots:
    void OnBackgroundChanged(const QImage& canvas);
    void OnSelectionChanged();

private:
    QPoint mousePos_;
    QSize lastSize_;
    int mode_;
    QLabel* hoverLabel_;
    QListWidget* layers_;
    QMap<QString, QGraphicsPixmapItem*> manager_;
    QSet<Drawable*> selection_;
    QVector<QPointer<Drawable>> copied_;
};
