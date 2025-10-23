#include "XAG3dUserDef.h"

#include "utils/blobs.hpp"
#include "utils/icp.h"
#include "utils/imgslice.h"
#include "utils/labelme.h"
#include "XAlgorithm.h"

XAG3dUserDef::XAG3dUserDef(const QByteArray& name, XObject* parent) :
    XAgrithm3D(name, parent)
{
    AXT_RESET_PROPERTIES;
}

XAG3dUserDef::~XAG3dUserDef()
{
}

bool XAG3dUserDef::execute(const QVariant& src, double pixelSize, const QVariantMap& userData, ResultMats& resultMats, ResultDatas& results)
{
    if (src.userType() != QMetaTypeId<XMat3D>::qt_metatype_id())
        return false;

    int blockSize = 53;
    double C = -17.0;
    const XMat3D& model = src.value<XMat3D>();
    cv::Rect frame(0, 0, model._cols(), model._rows());
    QString filePath = userData["ModelPath"].isNull() ? m_propModelPath : userData["ModelPath"].toString();
    labelme::model mdl = labelme::parse(filePath.toStdString());

    if (mdl.shapes.empty())
    {
        runTimeErrorMessage("未定义算法模板", false, true);
        return true;
    }

    if (!m_propLayerLocator)
    {
        runTimeErrorMessage("未定义层定位器", false, true);
        return true;
    }

    m_propLayerLocator->setMode(m_propMode == Debug ? X3DLayerLocator::Debug : X3DLayerLocator::Release);
    m_propLayerLocator->execute(model, userData);

    ShapeFilter<ShapeT> filter;

    filter << [&](const ShapeT& blob) {
        return (blob.getArea() > m_propMinBlobArea);
    };

    filter << [&](const ShapeT& blob) {
        auto roi = blob.boundingRect();
        float cx = roi.x + roi.width / 2;
        float cy = roi.y + roi.height / 2;
        float width = MIN(roi.width, roi.height);
        float height = MAX(roi.width, roi.height);
        float axisRadio = height / width;

        return (axisRadio > m_propMinAxisRadio) &&
               (axisRadio < m_propMaxAxisRadio) &&
               (width > m_propMinShortAxis) &&
               (width < m_propMaxShortAxis);
    };

        filter << [&](const ShapeT& blob) {
        cv::Rect roi = blob.boundingRect();
        float d1 = MIN(roi.tl().x, roi.tl().y);
        float d2 = MIN(abs(frame.width - roi.br().x), abs(frame.height - roi.br().y));
        return frame.contains(roi.tl()) && frame.contains(roi.br()) && (MIN(d1, d2) > 4);
    };

    int idx = 1;
    for (double offset : m_propLayerLocator->getOutReturnIndex())
    {
        cv::Mat slice = PlaneSlice(model, m_propLayerLocator->getOutNormal(), offset);

        cv::Mat canvas;
        cv::cvtColor(slice, canvas, cv::COLOR_GRAY2BGR);

        cv::Mat binary;
        if (m_propAutoBinarize)
            cv::adaptiveThreshold(slice, binary, 255, cv::ADAPTIVE_THRESH_MEAN_C, cv::THRESH_BINARY, blockSize, C);
        else
            cv::threshold(slice, binary, m_propIsoValue, 255, cv::THRESH_BINARY);

        std::vector<ShapeT> blobs;
        findBlobs(binary, blobs, filter);

        std::vector<cv::Point2f> p, pm;
        for (const auto& shp : mdl.shapes)
            pm.push_back(shp.centroid());

        for (const auto& blob : blobs)
            p.push_back(blob.getCentroid());

        auto match = icp(canvas, pm, p);

        cv::Mat matching = canvas.clone();
        for (const auto& blob : blobs)
            cv::polylines(matching, blob.get(), true, cv::Scalar(0, 255, 255));

        for (const auto& shp : mdl.shapes)
        {
            cv::Rect roi = shp.boundingRect();
            cv::Point offset = -static_cast<cv::Point>(match.T);
            cv::rectangle(matching, roi + offset, cv::Scalar(0, 255, 0), 2);

            if (shp.meta.is_null())
                continue;

            MetaPtr<XAlgorithm> algo;
            QString typeName = QString::fromStdString(shp.meta["name"].get<std::string>());
            algo.create(typeName, nullptr);
            algo.parse(shp.meta);

            cv::Mat mask = cv::Mat::zeros(roi.size(), CV_8U);
            shp.fill(mask, 255, -roi.tl());
            cv::Mat patch = slice(roi + offset).clone();
            QVariantMap userData;
            userData["image"] = QVariant::fromValue(patch);
            userData["mask"] = QVariant::fromValue(mask);

            algo->setParams(userData);
            algo->run();
            QVariantMap result = algo->getReturn();
            cv::Mat res = result["image"].value<cv::Mat>();
            res.copyTo(canvas(roi + offset));

            double solderArea = result["area"].toDouble();
            double bubbleRadio = result["bubble"].toDouble();

            if (m_propWithLabel)
            {
                QString info = QString("A%1,B%2%").arg(solderArea).arg(QString::number(bubbleRadio * 100, 'f', 1));
                cv::Point anchor = (roi + offset).br() + cv::Point(m_propAnchor.x(), m_propAnchor.y());
                cv::putText(canvas, info.toStdString(), anchor, cv::FONT_HERSHEY_SIMPLEX, m_propFontScale, cv::Scalar::all(255), 1);
            }
        }

        cv::imwrite("D:/TEMP/icp-debug.png", matching);
        resultMats[QString("slice-%1").arg(idx)] = QPair(true, canvas);
        idx++;
    }

    return true;
}

bool XAG3dUserDef::create(const QVariant& src, double pixelSize, const QVariantMap& userData, labelme::model& result)
{
    if (src.userType() != QMetaTypeId<XMat3D>::qt_metatype_id())
        return false;

    int blockSize = 53;
    double C = -17.0;
    const XMat3D& model = src.value<XMat3D>();
    cv::Rect frame(0, 0, model._cols(), model._rows());

    if (!m_propLayerLocator)
    {
        runTimeErrorMessage("未定义层定位器", false, true);
        return true;
    }

    m_propLayerLocator->setMode(m_propMode == Debug ? X3DLayerLocator::Debug : X3DLayerLocator::Release);
    m_propLayerLocator->execute(model, userData);

    ShapeFilter<ShapeT> filter;

    filter << [&](const ShapeT& blob) {
        return (blob.getArea() > m_propMinBlobArea);
    };

    filter << [&](const ShapeT& blob) {
        auto roi = blob.boundingRect();
        float cx = roi.x + roi.width / 2;
        float cy = roi.y + roi.height / 2;
        float width = MIN(roi.width, roi.height);
        float height = MAX(roi.width, roi.height);
        float axisRadio = height / width;

        return (axisRadio > m_propMinAxisRadio) &&
               (axisRadio < m_propMaxAxisRadio) &&
               (width > m_propMinShortAxis) &&
               (width < m_propMaxShortAxis);
    };

    filter << [&](const ShapeT& blob) {
        cv::Rect roi = blob.boundingRect();
        float d1 = MIN(roi.tl().x, roi.tl().y);
        float d2 = MIN(abs(frame.width - roi.br().x), abs(frame.height - roi.br().y));
        return frame.contains(roi.tl()) && frame.contains(roi.br()) && (MIN(d1, d2) > 4);
    };

    int idx = 1;
    for (double offset : m_propLayerLocator->getOutReturnIndex())
    {
        cv::Mat slice = PlaneSlice(model, m_propLayerLocator->getOutNormal(), offset);

        cv::Mat canvas;
        cv::cvtColor(slice, canvas, cv::COLOR_GRAY2BGR);

        cv::Mat binary;
        if (m_propAutoBinarize)
            cv::adaptiveThreshold(slice, binary, 255, cv::ADAPTIVE_THRESH_MEAN_C, cv::THRESH_BINARY, blockSize, C);
        else
            cv::threshold(slice, binary, m_propIsoValue, 255, cv::THRESH_BINARY);

        std::vector<ShapeT> blobs;
        findBlobs(binary, blobs, filter);

        result.image_data = slice;
        result.pixel_size = pixelSize;
        result.height = result.image_data.rows;
        result.width = result.image_data.cols;

        for (int i = 0; i < blobs.size(); i++)
        {
            labelme::shape shp{ labelme::shape_type::polygon, "roi", blobs[i].get(), cv::Mat{} };
            result.shapes.push_back(shp);
            shp.paint(canvas);
        }

        cv::imwrite("D:/TEMP/slice-" + std::to_string(idx) + ".png", canvas);
        idx++;
    }

    runTimeInfoMessage(tr("[%1] 模型已创建").arg(objectName()), false, true);

    return true;
}
