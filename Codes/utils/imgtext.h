#pragma once

#include "qImage2mat.h"
#include <QPainter>
#include <QImage>
#include <QTextDocument>

namespace utils
{
    inline cv::Mat drawText(const cv::Mat& image, const QString& text)
    {
        QImage qimage = utils::cvMatToQImage(image);
        QPainter painter(&qimage);
        painter.setRenderHint(QPainter::TextAntialiasing);

        QFont font("Arial", 12);
        painter.setFont(font);

        // 获取文本尺寸
        QFontMetrics metrics(font);

        int maxWidth = image.cols - 40;
        QRect rect = metrics.boundingRect(0, 0, maxWidth, 1000, Qt::TextWordWrap, text);
        rect.translate(20, 20); // 移动到起始位置
        QRect box = rect.adjusted(-5, -5, 5, 5); // 增加边距

        // 设置文本选项
        QTextOption textOption;
        textOption.setWrapMode(QTextOption::WordWrap);
        textOption.setAlignment(Qt::AlignLeft | Qt::AlignTop);

        // 绘制文本
        painter.setPen(Qt::black);
        painter.setBrush(Qt::white);
        painter.drawRect(box);
        painter.drawText(rect, text, textOption);
        painter.end();

        return QImageToCvMat(qimage);
    }

    inline QStringList columnExtract(const QStringList& data, int columnIndex, const QString& delimiter = ";")
    {
        int cols = data.front().split(delimiter).size();
        assert(columnIndex < cols);

        QSet<QString> set;
        for (const QString& row : data)
        {
            QStringList items = row.split(delimiter); // 按分隔符分割每行
            QStringList labels = items[columnIndex].split(",");
            for (QString& label : labels)
                set.insert(label); // 插入到集合中
        }
        return QStringList(set.begin(), set.end());
    }

    inline QStringList labelsExtract(const ResultDatas& data, const QString& delimiter = ";")
    {
        QSet<QString> set;
        for (const QString& key : data.keys())
        {
            if (key.startsWith("inl_") || !data[key].second.canConvert<QStringList>())
                continue;
            QStringList str = data[key].second.toStringList();
            for (const QString& row : str)
            {
                QStringList items = row.split(delimiter);
                QStringList labels = items.back().split(",");
                for (QString& label : labels)
                    set.insert(label); // 插入到集合中
            }
        }
        set.remove("PASS");
        return QStringList(set.begin(), set.end());
    }
}
