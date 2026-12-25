#pragma once

#include <QQuickImageProvider>

#include <memory>

class QFileIconProvider;

// 文件/文件夹系统图标提供者：通过 image://fileicon/<generic|path>/<id> 供 QML Image 使用；
// 底层 QFileIconProvider 首次请求时才创建，图标按请求尺寸生成，不读取文件内容
class FileIconProvider : public QQuickImageProvider
{
public:
    FileIconProvider();
    ~FileIconProvider() override;

    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requestedSize) override;

private:
    std::unique_ptr<QFileIconProvider> m_provider;
};
