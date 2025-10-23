#pragma once

#include "xalgorithmstdweld_global.h"
#include "../../CORE/AXVision/XAgrithm.h"

AXT_TYPEDEF_XOBJECT_METATYPE(X3DLLMaxQuality)
class XAGRITHMSTDWELD_EXPORT X3DLLMaxQuality : public X3DLayerLocator
{
    Q_OBJECT
    AXT_DECLARE_PROPERTY(int, SearchStart, QT_TR_NOOP("SearchStart"), QT_TR_NOOP(""))
    AXT_DECLARE_PROPERTY(int, SearchEnd, QT_TR_NOOP("SearchEnd"), QT_TR_NOOP(""))

public:
    Q_INVOKABLE X3DLLMaxQuality(const QByteArray& name, XObject* parent);
    ~X3DLLMaxQuality();

    virtual bool execute(const XMat3D& model, const QVariantMap& userData) override;

signals:
    void changedSearchStart(const int& val);
    void changedSearchEnd(const int& val);

protected:
    AXT_IMPLEMENT_PROPERTY(int, SearchStart, 0)
    AXT_IMPLEMENT_PROPERTY(int, SearchEnd, 999)
};
AXT_DECLARE_XOBJECT_METATYPE(X3DLLMaxQuality)

////////////////////////////////////////////////////////////////////

AXT_TYPEDEF_XOBJECT_METATYPE(X3DLLShapeExtract)
class XAGRITHMSTDWELD_EXPORT X3DLLShapeExtract : public X3DLayerLocator
{
    Q_OBJECT
    AXT_DECLARE_PROPERTY(int, SearchStart, QT_TR_NOOP("SearchStart"), QT_TR_NOOP(""))
    AXT_DECLARE_PROPERTY(int, SearchEnd, QT_TR_NOOP("SearchEnd"), QT_TR_NOOP(""))

    AXT_DECLARE_PROPERTY(int, IsoValue, QT_TR_NOOP("IsoValue"), QT_TR_NOOP(""))
    AXT_DECLARE_PROPERTY(bool, AutoBinarize, QT_TR_NOOP("AutoBinarize"), QT_TR_NOOP(""))
    AXT_DECLARE_PROPERTY(double, MinBlobArea, QT_TR_NOOP("MinBlobArea"), QT_TR_NOOP(""))
    AXT_DECLARE_PROPERTY(double, MinShortAxis, QT_TR_NOOP("MinShortAxis"), QT_TR_NOOP(""))
    AXT_DECLARE_PROPERTY(double, MaxShortAxis, QT_TR_NOOP("MaxShortAxis"), QT_TR_NOOP(""))
    AXT_DECLARE_PROPERTY(double, MinAxisRadio, QT_TR_NOOP("MinAxisRadio"), QT_TR_NOOP(""))
    AXT_DECLARE_PROPERTY(double, MaxAxisRadio, QT_TR_NOOP("MaxAxisRadio"), QT_TR_NOOP(""))
    AXT_DECLARE_PROPERTY(bool, FitInPlane, QT_TR_NOOP("FitInPlane"), QT_TR_NOOP(""))

public:
    Q_INVOKABLE X3DLLShapeExtract(const QByteArray& name, XObject* parent);
    ~X3DLLShapeExtract();

    virtual bool execute(const XMat3D& model, const QVariantMap& userData) override;

signals:
    void changedSearchStart(const int& val);
    void changedSearchEnd(const int& val);
    void changedIsoValue(const int& val);
    void changedAutoBinarize(bool val);
    void changedMinBlobArea(const double& val);
    void changedMinShortAxis(const double& val);
    void changedMaxShortAxis(const double& val);
    void changedMinAxisRadio(const double& val);
    void changedMaxAxisRadio(const double& val);
    void changedFitInPlane(bool val);

protected:
    AXT_IMPLEMENT_PROPERTY(int, SearchStart, 0)
    AXT_IMPLEMENT_PROPERTY(int, SearchEnd, 999)
    AXT_IMPLEMENT_PROPERTY(int, IsoValue, 128)
    AXT_IMPLEMENT_PROPERTY(bool, AutoBinarize, false)
    AXT_IMPLEMENT_PROPERTY(double, MinBlobArea, 120)
    AXT_IMPLEMENT_PROPERTY(double, MinShortAxis, 15)
    AXT_IMPLEMENT_PROPERTY(double, MaxShortAxis, 75)
    AXT_IMPLEMENT_PROPERTY(double, MinAxisRadio, 1.0)
    AXT_IMPLEMENT_PROPERTY(double, MaxAxisRadio, 10.0)
    AXT_IMPLEMENT_PROPERTY(bool, FitInPlane, true)
};
AXT_DECLARE_XOBJECT_METATYPE(X3DLLShapeExtract)
