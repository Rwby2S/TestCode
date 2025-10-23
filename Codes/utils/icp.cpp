#include "icp.h"
#include <iostream>
#include <opencv2/calib3d.hpp>
#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>

//#define ICP_DEBUG

cv::Point2f centroid(const std::vector<cv::Point2f>& points)
{
    cv::Point2f mean(0.f, 0.f);

    for (const auto& p : points)
        mean += p;

    mean.x /= static_cast<float>(points.size());
    mean.y /= static_cast<float>(points.size());
    return mean;
}

int find_closest(const std::vector<cv::Point2f>& points, const cv::Point2f& point)
{
    auto found = std::min_element(points.begin(), points.end(), [&point](const cv::Point2f& p1, const cv::Point2f& p2) {
        return cv::norm(p1 - point) < cv::norm(p2 - point);
    });
    return found - points.begin();
}

cv::Point2f centroid_align(const std::vector<cv::Point2f>& src, std::vector<cv::Point2f>& dst)
{
    cv::Point2f offset = centroid(src) - centroid(dst);
    for (auto& pt : dst)
        pt += offset;
    return offset;
}

IcpReporter icp(const cv::Mat& canvas, const std::vector<cv::Point2f>& src, const std::vector<cv::Point2f>& dst, int max_iterations, double eps)
{
    auto src_ = src;
    auto dst_ = dst;
    cv::Point2f init_offset = centroid_align(src_, dst_);

    cv::Matx22f R_ = cv::Matx22f::eye();
    cv::Point2f T_(0, 0);
    std::vector<double> distances(dst.size());
    int iter = 0;
    double toler = 32.0;
    IcpReporter res;
    std::vector<int> ind, closest(dst_.size(), -1);

    cv::Point2f src_c = centroid(src_);
    cv::Point2f dst_c = centroid(dst_);

    for (; iter < max_iterations; iter++)
    {
        double tolerance = MIN(cv::norm(src_c - dst_c) * 2 + toler, toler * 1.2);

#if defined(ICP_DEBUG)
        cv::Mat result = canvas.clone();
        std::cout << " ------- iter " << iter << " ------- \n";
        std::cout << "src center : " << src_c << "\n";
        std::cout << "dst center : " << dst_c << "\n";
        std::cout << "tolerance: " << tolerance << "\n";
#endif

        double t_nume = 0., t_deno = 0.;
        int matches = 0;

        for (int j = 0; j < dst_.size(); ++j)
        {
            int idx = find_closest(src_, dst_[j]);
            double dist = cv::norm(src_[idx] - dst_[j]);
#if defined(ICP_DEBUG)
            std::cout << src_[idx] << ", " << dst_[j] << ", " << dist << "\n";
#endif
            if (dist < tolerance)
            {
                t_nume += src_[idx].y * dst_[j].x - src_[idx].x * dst_[j].y;
                t_deno += src_[idx].x * dst_[j].x + src_[idx].y * dst_[j].y;
                closest[j] = idx;
                ind.push_back(j);
                matches++;
                toler = MAX(toler, dist);
            }
        }

#if defined(ICP_DEBUG)
        for (int j = 0; j < dst_.size(); ++j)
            cv::line(result, src_[closest[j]], dst_[j], cv::Scalar(0, 255, 255), 1, cv::LINE_AA);

        for (auto pt : src_)
            cv::drawMarker(result, pt, cv::Scalar(0, 255, 0), cv::MARKER_CROSS, 8);

        for (auto pt : dst_)
            cv::drawMarker(result, pt, cv::Scalar(255, 0, 0), cv::MARKER_CROSS, 8);
#endif

        if (!ind.empty())
        {
            src_c = cv::Point2f(0.f, 0.f);
            dst_c = cv::Point2f(0.f, 0.f);
            for (int id : ind)
            {
                src_c += src_[closest[id]];
                dst_c += dst_[id];
            }
            src_c.x /= static_cast<float>(ind.size());
            src_c.y /= static_cast<float>(ind.size());
            dst_c.x /= static_cast<float>(ind.size());
            dst_c.y /= static_cast<float>(ind.size());
        }

        if (matches == 0)
            break;

        double theta = std::atan2(t_nume, t_deno);

        cv::Matx22f R;
        R << std::cos(theta), -std::sin(theta), std::sin(theta), std::cos(theta);
        cv::Point2f T = src_c - R * dst_c;

#if defined(ICP_DEBUG)
        std::cout << " -------------- \n";
#endif

        double diff = 0.;
        for (int j = 0; j < dst_.size(); ++j)
        {
            dst_[j] = R * dst_[j] + T;
            if (closest[j] >= 0)
            {
                distances[j] = cv::norm(src_[closest[j]] - dst_[j]);
#if defined(ICP_DEBUG)
                std::cout << src_[closest[j]] << ", " << dst_[j] << ", " << distances[j] << "\n";
#endif
                diff += distances[j];
            }
        }
        diff /= static_cast<float>(matches);

#if defined(ICP_DEBUG)
        std::cout << "R iter: " << theta / CV_PI * 180.f << "\n";
        std::cout << "T iter: " << T << "\n";
        std::cout << "Matches: " << matches << "\n";
        std::cout << "Diff: " << diff << "\n";

        cv::imshow("debug", result);
        cv::waitKey();
#endif

        R_ = R * R_;
        T_ = R * T_ + T;

        if (diff < eps)
            break;
    }

    res.R = R_;
    res.T = T_ + init_offset;
    res.distances = distances;
    res.iter = iter;

    return res;
}
