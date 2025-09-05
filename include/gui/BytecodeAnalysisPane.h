#pragma once

#include <QWidget>
#include <QTreeWidget>
#include <QLabel>
#include <QString>
#include <QFileInfo>
#include <memory>

class BytecodeAnalysisPane : public QWidget
{
    Q_OBJECT

public:
    explicit BytecodeAnalysisPane(QWidget* parent = nullptr);
    ~BytecodeAnalysisPane() = default;

    void analyzeBytecodeFile(const QString& filepath);
    void clearAnalysis();

private:
    void setupTreeHeaders();
    void addAnalysisItem(const QString& property, const QString& value, QTreeWidgetItem* parent = nullptr);
    void analyzeFileStructure(const QFileInfo& fileInfo);
    void analyzeFileContents(const QString& filepath);

private:
    QTreeWidget* bytecode_tree_;
    QLabel* metadata_label_;
    QLabel* instructions_label_;
    
    QString current_file_path_;
};