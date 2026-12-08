#include "filemanagerwidget.h"

#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTreeView>
#include <QVBoxLayout>

FileManagerWidget::FileManagerWidget(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(6);

    // Корень — каталог данных приложения: там лежат файлы проекта.
    const QString root = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(root);

    m_model = new QFileSystemModel(this);
    m_model->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot);
    m_model->setReadOnly(false);
    m_model->setRootPath(root);

    m_pathLabel = new QLabel(root, this);
    m_pathLabel->setWordWrap(true);
    layout->addWidget(m_pathLabel);

    m_tree = new QTreeView(this);
    m_tree->setModel(m_model);
    m_tree->setRootIndex(m_model->index(root));
    m_tree->hideColumn(1);
    m_tree->hideColumn(2);
    m_tree->hideColumn(3);
    m_tree->header()->setStretchLastSection(true);
    layout->addWidget(m_tree, 1);

    auto *buttons = new QHBoxLayout();
    auto *openButton = new QPushButton(QStringLiteral("Открыть"), this);
    buttons->addWidget(openButton);
    buttons->addStretch();
    layout->addLayout(buttons);

    m_meta = new QPlainTextEdit(this);
    m_meta->setReadOnly(true);
    m_meta->setMaximumHeight(150);
    layout->addWidget(m_meta);

    connect(openButton, &QPushButton::clicked, this, &FileManagerWidget::openSelected);

    connect(m_tree->selectionModel(), &QItemSelectionModel::currentChanged,
            this, [this](const QModelIndex &, const QModelIndex &) { refreshMeta(); });

    refreshMeta();
}

QString FileManagerWidget::currentPath() const
{
    const QModelIndex index = m_tree->currentIndex();
    if (!index.isValid())
        return m_model->rootPath();
    return m_model->filePath(index);
}

void FileManagerWidget::refreshMeta()
{
    const QString path = currentPath();
    if (path.isEmpty())
        return;

    const QFileInfo info(path);
    QString text;
    text += QStringLiteral("Имя: %1\n").arg(info.fileName());
    text += QStringLiteral("Тип: %1\n").arg(info.isDir() ? QStringLiteral("каталог")
                                                         : QStringLiteral("файл"));
    text += QStringLiteral("Размер: %1\n").arg(QLocale().formattedDataSize(info.size()));
    text += QStringLiteral("Изменён: %1\n").arg(info.lastModified().toString(Qt::ISODate));
    text += QStringLiteral("Права: чтение %1, запись %2")
                .arg(info.isReadable() ? QStringLiteral("да") : QStringLiteral("нет"),
                     info.isWritable() ? QStringLiteral("да") : QStringLiteral("нет"));

    m_meta->setPlainText(text);
    m_pathLabel->setText(path);
}

void FileManagerWidget::openSelected()
{
    const QString path = currentPath();
    const QFileInfo info(path);
    if (!info.exists()) {
        QMessageBox::warning(this, QStringLiteral("Файлы"),
                             QStringLiteral("Объект не найден: %1").arg(path));
        return;
    }
    if (info.isFile()) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QMessageBox::warning(this, QStringLiteral("Файлы"),
                                 QStringLiteral("Не удалось открыть файл: %1")
                                     .arg(file.errorString()));
            return;
        }
        const QByteArray head = file.read(2048);
        m_meta->setPlainText(QStringLiteral("Просмотр (первые байты):\n\n")
                             + QString::fromUtf8(head));
    }
    refreshMeta();
}
