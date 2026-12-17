#pragma once

#include <QWidget>

class QFileSystemModel;
class QTreeView;
class QPlainTextEdit;
class QLabel;

// Панель файлов: дерево каталогов и метаинформация о выбранном объекте.
class FileManagerWidget : public QWidget
{
    Q_OBJECT

public:
    explicit FileManagerWidget(QWidget *parent = nullptr);

private slots:
    void showContextMenu(const QPoint &pos);
    void copySelected();
    void renameSelected();
    void deleteSelected();
    void openSelected();

private:
    QString currentPath() const;
    void refreshMeta();

    QFileSystemModel *m_model = nullptr;
    QTreeView *m_tree = nullptr;
    QPlainTextEdit *m_meta = nullptr;
    QLabel *m_pathLabel = nullptr;
};
