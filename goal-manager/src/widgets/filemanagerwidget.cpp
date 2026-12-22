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

namespace {
constexpr qint64 PREVIEW_LIMIT_BYTES = 2048;
}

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
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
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
    connect(m_tree, &QTreeView::customContextMenuRequested,
            this, &FileManagerWidget::showContextMenu);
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
        const QByteArray head = file.read(PREVIEW_LIMIT_BYTES);
        m_meta->setPlainText(QStringLiteral("Просмотр (первые байты):\n\n")
                             + QString::fromUtf8(head));
    }
    refreshMeta();
}

void FileManagerWidget::showContextMenu(const QPoint &pos)
{
    const QModelIndex index = m_tree->indexAt(pos);
    if (index.isValid())
        m_tree->setCurrentIndex(index);

    QMenu menu(this);
    QAction *openAction = menu.addAction(QStringLiteral("Открыть"));
    QAction *copyAction = menu.addAction(QStringLiteral("Копировать в…"));
    QAction *renameAction = menu.addAction(QStringLiteral("Переименовать…"));
    QAction *deleteAction = menu.addAction(QStringLiteral("Удалить"));
    menu.addSeparator();
    QAction *refreshAction = menu.addAction(QStringLiteral("Обновить сведения"));

    const bool hasSelection = index.isValid();
    copyAction->setEnabled(hasSelection);
    renameAction->setEnabled(hasSelection);
    deleteAction->setEnabled(hasSelection);

    QAction *chosen = menu.exec(m_tree->viewport()->mapToGlobal(pos));
    if (!chosen)
        return;

    if (chosen == openAction)
        openSelected();
    else if (chosen == copyAction)
        copySelected();
    else if (chosen == renameAction)
        renameSelected();
    else if (chosen == deleteAction)
        deleteSelected();
    else if (chosen == refreshAction)
        refreshMeta();
}

void FileManagerWidget::copySelected()
{
    const QString source = currentPath();
    const QFileInfo info(source);
    if (!info.exists()) {
        QMessageBox::warning(this, QStringLiteral("Копирование"),
                             QStringLiteral("Файл не найден: %1").arg(source));
        return;
    }
    if (info.isDir()) {
        QMessageBox::information(this, QStringLiteral("Копирование"),
                                 QStringLiteral("Копирование каталогов не поддерживается"));
        return;
    }

    const QString target = QFileDialog::getSaveFileName(
        this, QStringLiteral("Куда скопировать"), info.absolutePath() + QLatin1Char('/')
                                                       + info.fileName());
    if (target.isEmpty())
        return;

    if (QFile::exists(target)) {
        if (QMessageBox::question(this, QStringLiteral("Копирование"),
                                  QStringLiteral("Файл существует. Перезаписать?"))
            != QMessageBox::Yes)
            return;
        if (!QFile::remove(target)) {
            QMessageBox::warning(this, QStringLiteral("Копирование"),
                                 QStringLiteral("Не удалось удалить существующий файл назначения"));
            return;
        }
    }
    if (!QFile::copy(source, target)) {
        QMessageBox::warning(this, QStringLiteral("Копирование"),
                             QStringLiteral("Копирование не удалось (права или место)"));
        return;
    }
    refreshMeta();
}

void FileManagerWidget::renameSelected()
{
    const QString source = currentPath();
    const QFileInfo info(source);
    if (!info.exists()) {
        QMessageBox::warning(this, QStringLiteral("Переименование"),
                             QStringLiteral("Объект не найден: %1").arg(source));
        return;
    }

    bool ok = false;
    const QString name = QInputDialog::getText(this, QStringLiteral("Переименование"),
                                               QStringLiteral("Новое имя:"),
                                               QLineEdit::Normal, info.fileName(), &ok);
    if (!ok || name.isEmpty() || name == info.fileName())
        return;

    const QString target = info.absolutePath() + QLatin1Char('/') + name;
    if (QFile::exists(target)) {
        QMessageBox::warning(this, QStringLiteral("Переименование"),
                             QStringLiteral("Имя уже занято: %1").arg(name));
        return;
    }
    if (!QFile::rename(source, target)) {
        QMessageBox::warning(this, QStringLiteral("Переименование"),
                             QStringLiteral("Не удалось переименовать (права или файл занят)"));
        return;
    }
    refreshMeta();
}

void FileManagerWidget::deleteSelected()
{
    const QString path = currentPath();
    const QFileInfo info(path);
    if (!info.exists()) {
        QMessageBox::warning(this, QStringLiteral("Удаление"),
                             QStringLiteral("Объект не найден: %1").arg(path));
        return;
    }

    if (QMessageBox::question(this, QStringLiteral("Удаление"),
                              QStringLiteral("Удалить безвозвратно?\n%1").arg(path))
        != QMessageBox::Yes)
        return;

    bool ok = false;
    if (info.isDir()) {
        ok = QDir(path).removeRecursively();
    } else {
        QFile file(path);
        ok = file.remove();
        if (!ok)
            QMessageBox::warning(this, QStringLiteral("Удаление"),
                                 QStringLiteral("Не удалось удалить: %1").arg(file.errorString()));
    }
    if (info.isDir() && !ok) {
        QMessageBox::warning(this, QStringLiteral("Удаление"),
                             QStringLiteral("Не удалось удалить каталог"));
    }
    refreshMeta();
}
