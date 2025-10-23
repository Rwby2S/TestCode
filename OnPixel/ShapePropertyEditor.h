
#pragma once

#include <QDialog>
#include "XAlgorithm.h"
#include "SceneView.h"
#include "ObjectController.h"

class ShapePropertyEditor : public QDialog
{
    Q_OBJECT

public:
    ShapePropertyEditor(QWidget* parent = nullptr);
    void setShape(Drawable* shp);
    void apply();
    void restore();

private:
    Drawable* shape_ = nullptr;
    SceneView* boxView_ = nullptr;
    ObjectController* controller_ = nullptr;
    QList<cv::Mat> dataset_;
};


class AlgorithmPropertyEditor : public QDialog
{
    Q_OBJECT

public:
    AlgorithmPropertyEditor(QWidget* parent = nullptr);
    void setAlgorithm(MetaPtr<XAlgorithm> algo);
    void apply(SceneView* viewer);
    void restore(SceneView* viewer) const;
    void apply(const QSet<Drawable*>& shapes);
    void restore(const QSet<Drawable*>& shapes) const;

signals:
    void applied(bool checked = false);
    void restored(bool checked = false);

private:
    MetaPtr<XAlgorithm> algorithm_;
    ObjectController* controller_ = nullptr;
};

