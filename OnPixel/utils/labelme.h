#pragma once
#include <opencv2/imgproc.hpp>
#include "Common.h"

namespace labelme
{
    inline constexpr unsigned int hash(const char* str, int h = 0)
    {
        return !str[h] ? 5381 : (hash(str, h + 1) * 33) ^ str[h];
    }

    inline cv::Point2f to_normal(const cv::Point& pt, cv::Size frame)
    {
        float fx = 1.f / frame.width;
        float fy = 1.f / frame.height;
        return cv::Point2f(pt.x * fx - 0.5f, pt.y * fy - 0.5f);
    }

    inline cv::Point to_pixel(const cv::Point2f& pt, cv::Size frame, cv::Point anchor = cv::Point(0, 0))
    {
		cv::Point2f offset = cv::Point2f(frame.width * 0.5f, frame.height * 0.5f);
		if (anchor != cv::Point(0, 0))
			offset = anchor;
        return cv::Point2f(pt.x * frame.width, pt.y * frame.height) + offset;
    }

    enum class shape_type
    {
        rectangle,
        polygon,
        circle,
        ellipse,
        mask
    };

    ONPIXEL_EXPORT std::string to_string(shape_type type);
    ONPIXEL_EXPORT shape_type to_shape_type(const std::string& str);

    struct ONPIXEL_EXPORT shape
    {
        shape_type type;
        std::string label;
        std::vector<cv::Point2f> points;
        cv::Size frame;
		cv::Mat mask;
		QVariantMap meta;

        cv::Rect2f boundingRect(cv::Size region = cv::Size(0, 0), cv::Point anchor = cv::Point(0, 0)) const;
        cv::Point2f centroid() const;

        void fill(cv::Mat& canvas, double value = 255, cv::Point offset = cv::Point()) const;
        void paint(cv::Mat& canvas, cv::Scalar color = cv::Scalar(0, 255, 0), int thickness = 2, cv::Point offset = cv::Point()) const;
    };

    struct ONPIXEL_EXPORT model
    {
        int width, height;
        std::string image_path;
        cv::Mat image_data;
        std::vector<shape> shapes;
        double pixel_size = 1.0;
		QVariantMap meta;

        cv::Size size() const { return cv::Size(width, height); }
        shape* append(const std::vector<cv::Point>& contour, shape_type ty, std::string label);
        shape* append(const std::vector<cv::Point2f>& contour, shape_type ty, std::string label);
        void zoom(double psize);

        const shape* find(const std::string& label) const;
        std::vector<shape> findAll(const std::string& label) const;
        void dump(const std::string& path) const;
    };

    ONPIXEL_EXPORT model parse(const std::string& file_path);
}
