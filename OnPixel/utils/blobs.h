#pragma once

#include "Common.h"

#include <memory>
#include <functional>
#include <vector>
#include <opencv2/opencv.hpp>

#define DEF_LAZY_PROPERTY(type, name)       \
private:                                    \
    mutable type cached##name;              \
    mutable bool name##Calculated = false;  \
                                            \
public:                                     \
    type get##name() const                  \
    {                                       \
        if (!name##Calculated)              \
        {                                   \
            cached##name = compute##name(); \
            name##Calculated = true;        \
        }                                   \
        return cached##name;                \
    }

class ShapeT
{
    DEF_LAZY_PROPERTY(cv::Moments, Moments);
    DEF_LAZY_PROPERTY(cv::Point2d, Centroid);
    DEF_LAZY_PROPERTY(double, Area);
    DEF_LAZY_PROPERTY(double, ArcLength);
    DEF_LAZY_PROPERTY(double, Radius);
    DEF_LAZY_PROPERTY(double, Polarity);
    DEF_LAZY_PROPERTY(double, Convexity);
    DEF_LAZY_PROPERTY(double, Circularity);
    DEF_LAZY_PROPERTY(double, Confidence);

private:
    // 计算轮廓矩
    inline cv::Moments computeMoments() const
    {
        return cv::moments(get());
    }

    // 计算质心
    inline cv::Point2d computeCentroid() const
    {
        const cv::Moments& m = getMoments();
        return { m.m10 / m.m00, m.m01 / m.m00 };
    }

    // 计算面积
    inline double computeArea() const
    {
        const cv::Moments& m = getMoments();
        return m.m00;
    }

    // 计算弧长
    inline double computeArcLength() const
    {
        return cv::arcLength(get(), true);
    }

    // 计算半径
    inline double computeRadius() const
    {
        const cv::Moments& m = getMoments();

        // 标准化中心矩
        double mu20 = m.mu20 / m.m00;
        double mu02 = m.mu02 / m.m00;
        double mu11 = m.mu11 / m.m00;

        // 计算主要轴和次要轴的长度（用惯性矩表示）
        double major_axis_length = sqrt(2 * (mu20 + mu02 + sqrt(4 * mu11 * mu11 + (mu20 - mu02) * (mu20 - mu02))));
        double minor_axis_length = sqrt(2 * (mu20 + mu02 - sqrt(4 * mu11 * mu11 + (mu20 - mu02) * (mu20 - mu02))));
        return sqrt(major_axis_length * minor_axis_length);
    }

    // 计算极性
    inline double computePolarity() const
    {
        const cv::Moments& m = getMoments();

        // 标准化中心矩
        double mu20 = m.mu20 / m.m00;
        double mu02 = m.mu02 / m.m00;
        double mu11 = m.mu11 / m.m00;

        // 计算主要轴和次要轴的长度（用惯性矩表示）
        double major_axis_length = sqrt(2 * (mu20 + mu02 + sqrt(4 * mu11 * mu11 + (mu20 - mu02) * (mu20 - mu02))));
        double minor_axis_length = sqrt(2 * (mu20 + mu02 - sqrt(4 * mu11 * mu11 + (mu20 - mu02) * (mu20 - mu02))));

        // 极性比是主轴长度的比值
        return minor_axis_length > 1e-3 ? (major_axis_length / minor_axis_length) : 0;
    }

    // 计算凸性
    inline double computeConvexity() const
    {
        std::vector<cv::Point> hull;
        cv::convexHull(get(), hull);
        double hullArea = cv::contourArea(hull);
        return hullArea > 1e-2 ? getArea() / hullArea : 0;
    }

    // 计算圆度
    inline double computeCircularity() const
    {
        double area = getArea();
        double perimeter = cv::arcLength(get(), true);
        return (4 * CV_PI * area) / (perimeter * perimeter);
    }

    // 默认置信度
    virtual inline double computeConfidence() const { return 0; }

public:
    using ContourT = std::vector<cv::Point>;
    std::shared_ptr<ContourT> contour;

    ShapeT() = default;
    virtual ~ShapeT() = default;

    ShapeT(const std::vector<cv::Point>& points) :
        contour(std::make_shared<ContourT>(points))
    {
    }

    ShapeT(std::vector<cv::Point>&& points) :
        contour(std::make_shared<ContourT>(std::move(points)))
    {
    }

    ContourT& get() { return *contour; }
    const ContourT& get() const { return *contour; }

    // 计算所占区域
    cv::Rect boundingRect() const { return cv::boundingRect(get()); }

    // 筛选参数
    struct Params
    {
        Params()
        {
            filterByArea = false;
            minArea = 0;
            maxArea = std::numeric_limits<double>::max();

            filterByColor = false;
            blobColor = 0; // 大于 blobColor 为有效灰度

            filterByRadius = false;
            minRadius = 0;
            maxRadius = std::numeric_limits<double>::max();

            filterByMinAxis = false;
            minMinAxis = 0;
            maxMinAxis = std::numeric_limits<double>::max();

            filterByAxisRadio = false;
            minAxisRadio = 1.0;
            maxAxisRadio = std::numeric_limits<double>::max();

            filterByCircularity = false;
            minCircularity = 0;
            maxCircularity = std::numeric_limits<double>::max();

            filterByPolarity = false;
            minPolarity = 0;
            maxPolarity = std::numeric_limits<double>::max();

            filterByConvexity = false;
            minConvexity = 0;
            maxConvexity = std::numeric_limits<double>::max();
        }
        size_t minRepeatability;

        bool filterByColor;
        uchar blobColor;

        bool filterByArea;
        double minArea, maxArea;

        bool filterByRadius;
        double minRadius, maxRadius;

        bool filterByMinAxis;
        double minMinAxis, maxMinAxis;

        bool filterByAxisRadio;
        double minAxisRadio, maxAxisRadio;

        bool filterByCircularity;
        double minCircularity, maxCircularity;

        bool filterByPolarity;
        double minPolarity, maxPolarity;

        bool filterByConvexity;
        double minConvexity, maxConvexity;
    };
};

Q_DECLARE_METATYPE(cv::Point)
Q_DECLARE_METATYPE(ShapeT)

#ifdef ONPIXEL_LIB

#include <QPolygon>

class ShapeWrapper : public QObject
{
    Q_OBJECT
    Q_PROPERTY(double area READ area CONSTANT)
    Q_PROPERTY(double arcLength READ arcLength CONSTANT)
    Q_PROPERTY(double radius READ radius CONSTANT)
    Q_PROPERTY(double polarity READ polarity CONSTANT)
    Q_PROPERTY(double convexity READ convexity CONSTANT)
    Q_PROPERTY(double circularity READ circularity CONSTANT)
    Q_PROPERTY(QPointF centroid READ centroid CONSTANT)
    Q_PROPERTY(QPolygonF contour READ contour CONSTANT)

public:
    using QObject::QObject;

    explicit ShapeWrapper(const ShapeT& shape, QObject* parent = nullptr) :
        QObject(parent), shape_(shape) {}

    double area() const { return shape_.getArea(); }
    double arcLength() const { return shape_.getArcLength(); }
    double radius() const { return shape_.getRadius(); }
    double polarity() const { return shape_.getPolarity(); }
    double convexity() const { return shape_.getConvexity(); }
    double circularity() const { return shape_.getCircularity(); }

    QPointF centroid() const
    {
        auto pt = shape_.getCentroid();
        return QPointF(pt.x, pt.y);
    }

    QPolygon contour() const
    {
        QPolygon poly;
        if (shape_.contour)
        {
            poly.reserve(static_cast<int>(shape_.contour->size()));
            for (const auto& pt : *shape_.contour)
                poly.append(QPoint(pt.x, pt.y));
        }
        return poly;
    }

private:
    const ShapeT& shape_;
};

Q_DECLARE_METATYPE(ShapeWrapper*)
#endif

template<typename ShapeType>
struct ShapeFilter
{
    using FilterPtr = std::function<bool(const ShapeType&)>;
    std::vector<FilterPtr> filters;

    // 使用 lambda 表达式添加筛选器
    void operator<<(const FilterPtr& func) { filters.push_back(func); }

    // 应用筛选器
    bool operator()(const ShapeType& blob) const
    {
        for (const auto& filter : filters)
            if (!filter(blob))
                return false;
        return true;
    }
};

template<typename T>
void findBlobs(const cv::Mat& binary, std::vector<T>& blobs, const ShapeFilter<T>& filter = ShapeFilter<T>(), int mode = cv::RETR_EXTERNAL, int method = cv::CHAIN_APPROX_SIMPLE)
{
    blobs.clear();
    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(binary, contours, mode, method);

    std::vector<T> shapes(contours.size());
    std::vector<uchar> valid(contours.size(), 0);

#pragma omp parallel for
    for (int i = 0; i < (int)contours.size(); i++)
    {
        T shape(contours[i]);
        if (filter(shape))
        {
            valid[i] = 1;
            shapes[i] = std::move(shape);
        }
    }

    // 收集结果
    for (int i = 0; i < (int)contours.size(); i++)
    {
        if (valid[i])
        {
            blobs.emplace_back(std::move(shapes[i]));
        }
    }
}

template<typename T>
void findBlobs(const cv::Mat& binary, std::vector<T>& blobs, std::vector<cv::Vec4i>& hierarchy, const ShapeFilter<T>& filter = ShapeFilter<T>(), int mode = cv::RETR_TREE)
{
    blobs.clear();
    hierarchy.clear();

    std::vector<std::vector<cv::Point>> contours;
    std::vector<cv::Vec4i> hie;
    cv::findContours(binary, contours, hie, mode, cv::CHAIN_APPROX_SIMPLE);

    int count = 0;
    std::vector<int> map(contours.size());

    for (size_t i = 0; i < contours.size(); i++)
    {
        T shape(contours[i]);
        map[i] = filter(shape) ? count++ : -1;
        if (map[i] >= 0)
            blobs.push_back(shape);
    }

    hierarchy.resize(map.size());
    for (size_t i = 0; i < map.size(); i++)
    {
        if (map[i] >= 0)
        {
            for (int j = 0; j < 4; j++)
            {
                int idx = hie[i][j];
                hie[i][j] = idx < 0 ? idx : map[idx];
            }

            hierarchy[map[i]] = hie[i];
        }
    }
}
