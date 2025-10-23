#include "labelme.h"

#include "base64.h"
#include <opencv2/imgcodecs.hpp>

#include <iostream>
#include <fstream>

#include <filesystem>
namespace fs = std::filesystem;

//#include "nlohmann/json.hpp"
//using json = nlohmann::json;

std::string labelme::to_string(shape_type type)
{
    switch (type)
    {
    case shape_type::rectangle:
        return "rectangle";
    case shape_type::mask:
        return "mask";
    case shape_type::polygon:
        return "polygon";
    case shape_type::circle:
        return "circle";
    case shape_type::ellipse:
        return "ellipse";
    default:
        return "unknown";
    }
}

labelme::shape_type labelme::to_shape_type(const std::string& str)
{
    switch (hash(str.c_str()))
    {
    case hash("rectangle"):
        return shape_type::rectangle;
    case hash("mask"):
        return shape_type::mask;
    case hash("polygon"):
        return shape_type::polygon;
    case hash("circle"):
        return shape_type::circle;
    case hash("ellipse"):
        return shape_type::ellipse;
    default:
        throw std::invalid_argument("Invalid shape type: " + str);
    }
}

inline std::vector<cv::Point2f> in_shape(const std::vector<cv::Point2f>& pts, labelme::shape_type ty)
{
    switch (ty)
    {
    case labelme::shape_type::rectangle:
    {
        float min_x = FLT_MAX;
        float max_x = -FLT_MAX;
        float min_y = FLT_MAX;
        float max_y = -FLT_MAX;
        for (const auto& pt : pts)
        {
            min_x = MIN(pt.x, min_x);
            min_y = MIN(pt.y, min_y);
            max_x = MAX(pt.x, max_x);
            max_y = MAX(pt.y, max_y);
        }

        return { cv::Point2f(min_x, min_y), cv::Point2f(max_x, max_y) };
    }
    default:
        return pts;
    }
}

cv::Rect2f labelme::shape::boundingRect(cv::Size region, cv::Point anchor) const
{
    float min_x = FLT_MAX;
    float max_x = -FLT_MAX;
    float min_y = FLT_MAX;
    float max_y = -FLT_MAX;
    for (const auto& pt : points)
    {
        min_x = MIN(pt.x, min_x);
        min_y = MIN(pt.y, min_y);
        max_x = MAX(pt.x, max_x);
        max_y = MAX(pt.y, max_y);
    }

    // 如果没有给图像尺寸，则按相对坐标给出矩形区域
    cv::Rect2f bounding(min_x, min_y, max_x - min_x, max_y - min_y);
    if (region.width == 0 || region.height == 0)
        region = frame;

    cv::Point2f offset = cv::Point2f(region.width * 0.5f, region.height * 0.5f);
    if (anchor != cv::Point(0, 0))
        offset = anchor;

    bounding.x = bounding.x * region.width;
    bounding.y = bounding.y * region.height;
    bounding.width *= region.width;
    bounding.height *= region.height;
    return bounding + offset;
}

cv::Point2f labelme::shape::centroid() const
{
    cv::Point2f mean(0.f, 0.f);
    for (const auto& p : points)
        mean += p;

    mean.x /= static_cast<float>(points.size());
    mean.y /= static_cast<float>(points.size());

    return mean;
}

void labelme::shape::fill(cv::Mat& canvas, double value, cv::Point offset) const
{
    cv::Point anchor(canvas.cols / 2, canvas.rows / 2);

    switch (type)
    {
    case shape_type::rectangle:
        cv::rectangle(canvas, to_pixel(points.front(), frame, anchor) + offset, to_pixel(points.back(), frame, anchor) + offset, cv::Scalar(value), -1);
        break;
    case shape_type::mask:
    {
        cv::Rect roi(to_pixel(points.front(), frame, anchor) + offset,
                     to_pixel(points.back(), frame, anchor) + offset + cv::Point(1, 1));
        canvas(roi).setTo(value, mask);
        break;
    }
    case shape_type::polygon:
    {
        std::vector<cv::Point> pts(points.size());
        for (int i = 0; i < points.size(); i++)
            pts[i] = to_pixel(points[i], frame, anchor) + offset;
        cv::fillPoly(canvas, pts, cv::Scalar(value));
        break;
    }
    case shape_type::circle:
    {
        cv::Point2f center = to_pixel(points.front(), frame, anchor) + offset;
        cv::Point2f edge = to_pixel(points.back(), frame, anchor) + offset;
        double r = cv::norm(edge - center);
        cv::circle(canvas, center, r, cv::Scalar(value), -1);
        break;
    }
    default:
        throw std::invalid_argument("Invalid shape type: " + to_string(type));
    }
}

void labelme::shape::paint(cv::Mat& canvas, cv::Scalar color, int thickness, cv::Point offset) const
{
    cv::Point anchor(canvas.cols / 2, canvas.rows / 2);

    switch (type)
    {
    case shape_type::rectangle:
        cv::rectangle(canvas, to_pixel(points.front(), frame, anchor) + offset, to_pixel(points.back(), anchor) + offset, color, thickness);
        break;
    case shape_type::mask:
    {
        cv::Mat colored = cv::Mat::zeros(mask.size(), canvas.type());
        colored.setTo(color, mask);
        cv::Rect roi(to_pixel(points.front(), frame, anchor) + offset,
                     to_pixel(points.back(), frame, anchor) + offset + cv::Point(1, 1));
        cv::addWeighted(canvas(roi), 0.75, colored, 0.25, 1.0, canvas(roi));
        break;
    }
    case shape_type::polygon:
    {
        std::vector<cv::Point> pts(points.size());
        for (int i = 0; i < points.size(); i++)
            pts[i] = to_pixel(points[i], frame, anchor) + offset;
        cv::polylines(canvas, pts, true, color, thickness);
        break;
    }
    case shape_type::circle:
    {
        cv::Point2f center = to_pixel(points.front(), frame, anchor) + offset;
        cv::Point2f edge = to_pixel(points.back(), frame, anchor) + offset;
        double r = cv::norm(edge - center);
        cv::circle(canvas, center, r, color, thickness);
        break;
    }
    case shape_type::ellipse:
    {
        cv::Point2f center = to_pixel(points.front(), frame, anchor) + offset;
        cv::Point2f p1 = to_pixel(points[1], frame, anchor) + offset;
        cv::Point2f p2 = to_pixel(points[2], frame, anchor) + offset;
        cv::Size axes(cv::norm(p1 - center), cv::norm(p2 - center));
        double angle = std::atan2(p1.y - center.y, p1.x - center.x);
        cv::ellipse(canvas, center, axes, angle / CV_PI * 180., 0, 360, color, thickness);
        break;
    }
    default:
        throw std::invalid_argument("Invalid shape type: " + to_string(type));
    }
}

labelme::shape* labelme::model::append(const std::vector<cv::Point>& contour, shape_type ty, std::string label)
{
    cv::Size frame(width, height);

    std::vector<cv::Point2f> normalized(contour.size());
    for (int i = 0; i < contour.size(); i++)
        normalized[i] = to_normal(contour[i], frame);

    shapes.push_back(shape{ ty, label, in_shape(normalized, ty), frame });
    return &shapes.back();
}

labelme::shape* labelme::model::append(const std::vector<cv::Point2f>& contour, shape_type ty, std::string label)
{
    cv::Size frame(width, height);
    shapes.push_back(shape{ ty, label, in_shape(contour, ty), frame });
    return &shapes.back();
}

void labelme::model::zoom(double psize /* 缩放到目标放大倍率 */)
{
    double factor = pixel_size / psize;

    for (int i = 0; i < shapes.size(); i++)
    {
        shapes[i].frame.width *= factor;
        shapes[i].frame.height *= factor;
    }

    pixel_size = psize;
}

const labelme::shape*
labelme::model::find(const std::string& label) const
{
    for (const auto& shape : shapes)
        if (shape.label == label)
            return &shape;
    return nullptr;
}

std::vector<labelme::shape> labelme::model::findAll(const std::string& label) const
{
    std::vector<shape> ret;
    for (const auto& shape : shapes)
        if (shape.label == label)
            ret.push_back(shape);
    return ret;
}

#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>
#include <QFile>
#include <QBuffer>
#include <QByteArray>
#include <QImage>
#include <QJsonValue>
#include <QVariantMap>
#include <QDebug>
#include <QImage>

void labelme::model::dump(const std::string& path) const
{
    QJsonObject labelme;

    // 基本信息
    labelme["version"] = "4.5.6";

    QJsonObject flags;
    flags["normalized"] = true;
    labelme["flags"] = flags;

    labelme["imagePath"] = QString::fromStdString(image_path);
    labelme["pixelSize"] = pixel_size;

    // 将 cv::Mat 转为 base64 编码
    std::vector<uchar> buf;
    cv::imencode(".jpg", image_data, buf);
    QByteArray byteArray(reinterpret_cast<const char*>(buf.data()), buf.size());
    QString encoded = QString::fromStdString(base64_encode(reinterpret_cast<const unsigned char*>(buf.data()), buf.size()));

    labelme["imageData"] = encoded;
    labelme["imageHeight"] = static_cast<int>(height);
    labelme["imageWidth"] = static_cast<int>(width);

    // meta 转换（假设 meta 是 QVariantMap 或可转 QJsonObject）
    labelme["meta"] = QJsonObject::fromVariantMap(meta);

    // shapes 数组
    QJsonArray shapesArray;
    for (const auto& shp : shapes)
    {
        QJsonObject shape;
        shape["label"] = QString::fromStdString(shp.label);
        shape["group_id"] = QJsonValue::Null;
        shape["shape_type"] = QString::fromStdString(to_string(shp.type));

        shape["flags"] = QJsonObject();
        shape["meta"] = QJsonObject::fromVariantMap(shp.meta);

        QJsonArray pointsArray;
        for (const auto& pt : shp.points)
        {
            QJsonArray point;
            point.append(pt.x);
            point.append(pt.y);
            pointsArray.append(point);
        }
        shape["points"] = pointsArray;

        shapesArray.append(shape);
    }

    labelme["shapes"] = shapesArray;

    // 写入 JSON 文件
    QJsonDocument doc(labelme);
    QFile file(QString::fromStdString(path));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qWarning() << "Failed to open file for writing:" << QString::fromStdString(path);
        return;
    }

    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();
}

labelme::model labelme::parse(const std::string& file_path)
{
    QString qFilePath = QString::fromStdString(file_path);
    QFileInfo fileInfo(qFilePath);
    QDir folder = fileInfo.dir(); // 获取上级目录

    QFile file(qFilePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        qWarning() << "Failed to open file:" << qFilePath;
        return model{};
    }

    QByteArray jsonData = file.readAll();
    file.close();

    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(jsonData, &parseError);
    if (parseError.error != QJsonParseError::NoError)
    {
        qWarning() << "Failed to parse JSON:" << parseError.errorString();
        return model{};
    }

    QJsonObject j = doc.object();
    model mdl;

    // normalized
    bool normalized = false;
    if (j.contains("flags") && j["flags"].isObject())
    {
        QJsonObject flags = j["flags"].toObject();
        if (flags.contains("normalized"))
        {
            QJsonValue v = flags["normalized"];
            if (v.isBool())
                normalized = v.toBool();
            else if (v.isString())
                normalized = (v.toString() == "true");
        }
    }

    // image path
    QString imagePath = j.value("imagePath").toString();
    QString absImagePath = folder.absoluteFilePath(imagePath);
    mdl.image_path = absImagePath.toStdString();

    // load image
    mdl.image_data = cv::imread(mdl.image_path, cv::IMREAD_COLOR);
    mdl.width = j.value("imageWidth").toInt();
    mdl.height = j.value("imageHeight").toInt();

    // meta
    if (j.contains("meta") && j["meta"].isObject())
        mdl.meta = QJsonDocument(j["meta"].toObject()).toVariant().toJsonObject().toVariantMap();

    // shapes
    if (j.contains("shapes") && j["shapes"].isArray())
    {
        QJsonArray shapes = j["shapes"].toArray();

        for (const auto& s : shapes)
        {
            QJsonObject sh = s.toObject();
            QString type = sh.value("shape_type").toString();
            QString label = sh.value("label").toString();
            shape* shp = nullptr;

            if (!normalized)
            {
                std::vector<cv::Point> points;
                QJsonArray pts = sh.value("points").toArray();
                for (const auto& p : pts)
                {
                    QJsonArray pt = p.toArray();
                    if (pt.size() >= 2)
                    {
                        double x = pt[0].toDouble();
                        double y = pt[1].toDouble();
                        points.emplace_back(cvRound(x), cvRound(y));
                    }
                }
                shp = mdl.append(points, to_shape_type(type.toStdString()), label.toStdString());
            }
            else
            {
                std::vector<cv::Point2f> points;
                QJsonArray pts = sh.value("points").toArray();
                for (const auto& p : pts)
                {
                    QJsonArray pt = p.toArray();
                    if (pt.size() >= 2)
                    {
                        double x = pt[0].toDouble();
                        double y = pt[1].toDouble();
                        points.emplace_back(static_cast<float>(x), static_cast<float>(y));
                    }
                }
                shp = mdl.append(points, to_shape_type(type.toStdString()), label.toStdString());
            }

            // mask
            cv::Mat mask;
            if (sh.contains("mask") && !sh["mask"].isNull())
            {
                QString maskBase64 = sh.value("mask").toString();
                QByteArray decoded = QByteArray::fromBase64(maskBase64.toUtf8());
                std::vector<unsigned char> raw(decoded.begin(), decoded.end());
                mask = cv::imdecode(raw, cv::IMREAD_ANYDEPTH);
            }
            shp->mask = mask;

            // meta
            if (sh.contains("meta") && sh["meta"].isObject())
                shp->meta = QJsonDocument(sh["meta"].toObject()).toVariant().toJsonObject().toVariantMap();
        }
    }

    return mdl;
}
