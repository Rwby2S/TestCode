#pragma once

#include <memory>
#include <functional>
#include <vector>
#include <opencv2/opencv.hpp>

#define DEF_LAZY_PROPERTY(type, name) \
private: \
    mutable type cached##name; \
    mutable bool name##Calculated = false; \
public: \
    type get##name() const { \
        if (!name##Calculated) { \
            cached##name = compute##name(); \
            name##Calculated = true; \
        } \
        return cached##name; \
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
    inline double computeArcLength() const {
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
        return minor_axis_length > 1.0 ? (major_axis_length / minor_axis_length) : 0;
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
void findBlobs(const cv::Mat& binary, std::vector<T>& blobs, const ShapeFilter<T>& filter = ShapeFilter<T>())
{
    blobs.clear();
    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(binary, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

    std::vector<bool> valid(contours.size());

#pragma omp parallel for
    for (int i = 0; i < contours.size(); i++)
    {
        T shape(contours[i]);
        valid[i] = filter(shape);
    }

    for (int i = 0; i < valid.size(); i++)
    {
        if (valid[i])
        {
            T shape(contours[i]);
            blobs.emplace_back(shape);
        }
    }
}


