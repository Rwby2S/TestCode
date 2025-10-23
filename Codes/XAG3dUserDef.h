#pragma once

#include "xalgorithmstdweld_global.h"
#include "../../CORE/AXVision/XAgrithm.h"
#include "utils/labelme.h"

AXT_TYPEDEF_XOBJECT_METATYPE(XAG3dUserDef)

class XAGRITHMSTDWELD_EXPORT XAG3dUserDef : public XAgrithm3D
{
    Q_OBJECT

    AXT_DECLARE_PROPERTY(int, IsoValue, QT_TR_NOOP("IsoValue"), QT_TR_NOOP(""))
    AXT_DECLARE_PROPERTY(bool, AutoBinarize, QT_TR_NOOP("AutoBinarize"), QT_TR_NOOP(""))
    AXT_DECLARE_PROPERTY(double, MinBlobArea, QT_TR_NOOP("MinBlobArea"), QT_TR_NOOP(""))
    AXT_DECLARE_PROPERTY(double, MinShortAxis, QT_TR_NOOP("MinShortAxis"), QT_TR_NOOP(""))
    AXT_DECLARE_PROPERTY(double, MaxShortAxis, QT_TR_NOOP("MaxShortAxis"), QT_TR_NOOP(""))
    AXT_DECLARE_PROPERTY(double, MinAxisRadio, QT_TR_NOOP("MinAxisRadio"), QT_TR_NOOP(""))
    AXT_DECLARE_PROPERTY(double, MaxAxisRadio, QT_TR_NOOP("MaxAxisRadio"), QT_TR_NOOP(""))

    AXT_DECLARE_PROPERTY(bool, WithLabel, QT_TR_NOOP("WithLabel"), QT_TR_NOOP(""))
    AXT_DECLARE_PROPERTY(QPoint, Anchor, QT_TR_NOOP("Anchor"), QT_TR_NOOP(""))
    AXT_DECLARE_PROPERTY(double, FontScale, QT_TR_NOOP("FontScale"), QT_TR_NOOP(""))

public:
    Q_INVOKABLE XAG3dUserDef(const QByteArray& name, XObject* parent);
    ~XAG3dUserDef();

    virtual bool execute(const QVariant& src, double pixelSize, const QVariantMap& userData, ResultMats& resultMats, ResultDatas& results);
    bool create(const QVariant& src, double pixelSize, const QVariantMap& userData, labelme::model& result);

signals:
    void changedIsoValue(const int& val);
    void changedAutoBinarize(bool val);
    void changedMinBlobArea(const double& val);
    void changedMinShortAxis(const double& val);
    void changedMaxShortAxis(const double& val);
    void changedMinAxisRadio(const double& val);
    void changedMaxAxisRadio(const double& val);
    void changedWithLabel(bool val);
    void changedAnchor(const QPoint& val);
    void changedFontScale(const double& val);

public slots:

protected:
    AXT_IMPLEMENT_PROPERTY(int, IsoValue, 128)
    AXT_IMPLEMENT_PROPERTY(bool, AutoBinarize, false)
    AXT_IMPLEMENT_PROPERTY(double, MinBlobArea, 100)
    AXT_IMPLEMENT_PROPERTY(double, MinShortAxis, 15)
    AXT_IMPLEMENT_PROPERTY(double, MaxShortAxis, 75)
    AXT_IMPLEMENT_PROPERTY(double, MinAxisRadio, 1.0)
    AXT_IMPLEMENT_PROPERTY(double, MaxAxisRadio, 10.0)

    AXT_IMPLEMENT_PROPERTY(bool, WithLabel, true)
    AXT_IMPLEMENT_PROPERTY(QPoint, Anchor, QPoint(2, -10))
    AXT_IMPLEMENT_PROPERTY(double, FontScale, 0.5)
};

AXT_DECLARE_XOBJECT_METATYPE(XAG3dUserDef)
