#pragma once

#include "Common.h"
#include "XAlgorithm.h"

class ThumbnailButton;
class VariablePanel;
class WorkflowPanel;

class ONPIXEL_EXPORT XProcess : public QObject
{
    Q_OBJECT

public:
    enum class XState
    {
        Pending,
        Running,
        Finished,
        Failed
    };
    Q_ENUM(XState)

    DEF_SIGNED_PROPERTY_WITH_ALIAS(QString, Name, "名称")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(XState, State, "状态")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(MetaPtr<XAlgorithm>, Algorithm, "算法")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(Watcher<XAlgorithm>, Prev, "前处理")
    DEF_PROPERTY(QVariantMap, UserData)

public:
    using QObject::QObject;

    XProcess(QObject* parent = nullptr);
    XProcess*& Next() { return next_; }

    void mergeWith(const QVariantMap& other)
    {
        for (auto it = other.constBegin(); it != other.constEnd(); ++it)
            m_UserData.insert(it.key(), it.value());
    }

    // 允许外部使用 operator[] 读写 UserData
    QVariant& operator[](const QString& key)
    {
        return m_UserData[key];
    }

    const QVariant operator[](const QString& key) const
    {
        return m_UserData.value(key);
    }

    QVariantMap run()
    {
        QVariantMap ret;
        setState(XProcess::XState::Pending);

        try
        {
            if (m_Algorithm)
            {
                setState(XProcess::XState::Running);
                m_Algorithm->setParams(m_UserData);
                m_Algorithm->run();
                ret = m_Algorithm->getReturn();
                setState(XProcess::XState::Finished);
            }
        }
        catch (const std::runtime_error& err)
        {
            qWarning() << m_Name << "-" << m_Algorithm.typeName() << "rt-err:" << err.what();
            setState(XProcess::XState::Failed);
        }
        catch (const cv::Exception& err)
        {
            qWarning() << m_Name << "-" << m_Algorithm.typeName() << "opencv-err:" << err.what();
            setState(XProcess::XState::Failed);
        }
        catch (...)
        {
            qWarning() << m_Name << "-" << m_Algorithm.typeName() << "unknown-err.";
            setState(XProcess::XState::Failed);
        }

        return ret;
    }

private:
    XProcess* next_ = nullptr;
};

Q_DECLARE_METATYPE(MetaPtr<XProcess>)

class XProcessWorker : public QObject
{
    Q_OBJECT
public:
    explicit XProcessWorker(XProcess* process) :
        process_(process) {}

public slots:
    void run()
    {
        emit finished(process_->run());
    }

signals:
    void finished(const QVariantMap& data);

private:
    XProcess* process_;
};

class ONPIXEL_EXPORT ProcessScheduler : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    inline void append(XProcess* process)
    {
        process->setParent(this);
        queue_.append(process);
        queue_.back()->Next() = process;
    }

    void start()
    {
        if (processing_ || queue_.isEmpty())
            return;

        idx_ = 0;
        processing_ = true;
        doNext();
    }

    void pause()
    {
        if (processing_ && !queue_.isEmpty())
            paused_ = true;
    }

    void reset(bool keep_start = true)
    {
        idx_ = 0;
        if (!queue_.isEmpty())
        {
            if (keep_start)
            {
                queue_.remove(1, queue_.size() - 1); // 删除下标1到最后
                queue_.first()->Next() = nullptr;
            }
            else
                queue_.clear(); // 删除全部
        }
    }

    QVariantMap userData() const { return queue_.isEmpty() ? QVariantMap() : queue_.last()->getUserData(); }
    QVector<MetaPtr<XProcess>>& processes() { return queue_; }
    const QVector<MetaPtr<XProcess>>& processes() const { return queue_; }
    MetaPtr<XProcess> last() { return queue_.isEmpty() ? MetaPtr<XProcess>() : queue_.last(); }

signals:
    void procFinished();
    void procAdded(XProcess* proc);
    void procUpdated(XProcess* proc);

private:
    int idx_ = 0;
    bool processing_ = false;
    bool paused_ = false;
    QVector<MetaPtr<XProcess>> queue_;

    void doNext()
    {
        if (idx_ >= queue_.size())
        {
            qDebug() << "FINISHED...";
            processing_ = false;
            emit procFinished();
            return;
        }

        qDebug() << "start" << idx_ << "...";

        XProcess* process = queue_[idx_++].get();
        auto* thread = new QThread(this);
        auto* worker = new XProcessWorker(process);

        worker->moveToThread(thread);

        connect(thread, &QThread::started, worker, &XProcessWorker::run);
        connect(worker, &XProcessWorker::finished, this, [=](const QVariantMap& data) {
            worker->deleteLater();
            qDebug() << "finished" << idx_ - 1 << "...";

            if (process->getState() == XProcess::XState::Finished)
            {
                bool is_last = idx_ == queue_.size();
                XProcess* after = is_last ? new XProcess(this) : queue_[idx_].get();
                after->mergeWith(data);

                if (is_last)
                {
                    after->setName(process->getName() + "*");
                    emit procAdded(after);
                }
                else
                    emit procUpdated(after);
            }

            QTimer::singleShot(0, this, [this]() {
                doNext(); // 调用下一轮
            });

            thread->quit();
        });

        connect(thread, &QThread::finished, thread, &QThread::deleteLater);
        thread->start();
    }
};
