#include "gui/BytecodeAnalysisPane.h"
#include <QVBoxLayout>
#include <QTreeWidget>
#include <QLabel>
#include <QFile>
#include <QFileInfo>
#include <QCryptographicHash>

BytecodeAnalysisPane::BytecodeAnalysisPane(QWidget* parent)
    : QWidget(parent)
    , bytecode_tree_(nullptr)
    , metadata_label_(nullptr)
    , instructions_label_(nullptr)
{
    // Note: The UI elements are created by the .ui file
    // We need to find them using findChild once the UI is set up
}

void BytecodeAnalysisPane::setupTreeHeaders()
{
    if (!bytecode_tree_) return;
    
    bytecode_tree_->setColumnCount(2);
    QStringList headers;
    headers << "Property" << "Value";
    bytecode_tree_->setHeaderLabels(headers);
    bytecode_tree_->setColumnWidth(0, 150);
}

void BytecodeAnalysisPane::analyzeBytecodeFile(const QString& filepath)
{
    current_file_path_ = filepath;
    
    if (!bytecode_tree_ || !metadata_label_ || !instructions_label_) {
        // Find UI elements created by the .ui file
        bytecode_tree_ = findChild<QTreeWidget*>("bytecodeTreeWidget");
        metadata_label_ = findChild<QLabel*>("bytecodeMetadataLabel");
        instructions_label_ = findChild<QLabel*>("bytecodeInstructionsLabel");
        
        if (bytecode_tree_) {
            setupTreeHeaders();
        }
    }
    
    if (!bytecode_tree_ || !metadata_label_ || !instructions_label_) {
        return; // UI elements not found
    }
    
    // Enable the tree widget and clear placeholder
    bytecode_tree_->setEnabled(true);
    bytecode_tree_->clear();
    
    // Update metadata label
    QFileInfo fileInfo(filepath);
    metadata_label_->setText(QString("File: %1").arg(fileInfo.fileName()));
    
    // Hide instructions placeholder
    instructions_label_->hide();
    
    // Analyze file structure
    analyzeFileStructure(fileInfo);
    
    // Analyze file contents
    analyzeFileContents(filepath);
    
    // Expand all items
    bytecode_tree_->expandAll();
}

void BytecodeAnalysisPane::clearAnalysis()
{
    if (bytecode_tree_) {
        bytecode_tree_->clear();
        bytecode_tree_->setEnabled(false);
    }
    
    if (metadata_label_) {
        metadata_label_->setText("File: Not selected");
    }
    
    if (instructions_label_) {
        instructions_label_->setText("Select bytecode file to view analysis...");
        instructions_label_->show();
    }
    
    current_file_path_.clear();
}

void BytecodeAnalysisPane::analyzeFileStructure(const QFileInfo& fileInfo)
{
    // File Information section
    QTreeWidgetItem* fileItem = new QTreeWidgetItem(bytecode_tree_);
    fileItem->setText(0, "File Information");
    fileItem->setText(1, "");
    
    addAnalysisItem("Name", fileInfo.fileName(), fileItem);
    addAnalysisItem("Size", QString("%1 bytes").arg(fileInfo.size()), fileItem);
    addAnalysisItem("Path", fileInfo.absoluteFilePath(), fileItem);
    addAnalysisItem("Modified", fileInfo.lastModified().toString("yyyy-MM-dd hh:mm:ss"), fileItem);
}

void BytecodeAnalysisPane::analyzeFileContents(const QString& filepath)
{
    QFile file(filepath);
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    
    QByteArray fileData = file.readAll();
    file.close();
    
    // Content Analysis section
    QTreeWidgetItem* contentItem = new QTreeWidgetItem(bytecode_tree_);
    contentItem->setText(0, "Content Analysis");
    contentItem->setText(1, "");
    
    // Basic content analysis
    addAnalysisItem("Data Size", QString("%1 bytes").arg(fileData.size()), contentItem);
    
    // Checksum calculation
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(fileData);
    QString checksum = hash.result().toHex();
    addAnalysisItem("SHA256", checksum, contentItem);
    
    // Basic format detection (placeholder for future enhancement)
    QString format = "Binary";
    if (fileData.size() > 0) {
        // Simple heuristic - look for common patterns
        if (fileData.startsWith("ELF") || fileData.contains("ELF")) {
            format = "ELF Binary";
        } else if (fileData.contains("CockpitVM")) {
            format = "CockpitVM Bytecode";
        }
    }
    addAnalysisItem("Detected Format", format, contentItem);
    
    // Hex preview (first 64 bytes)
    QTreeWidgetItem* hexItem = new QTreeWidgetItem(contentItem);
    hexItem->setText(0, "Hex Preview (first 64 bytes)");
    
    int previewSize = qMin(64, fileData.size());
    QString hexPreview;
    for (int i = 0; i < previewSize; ++i) {
        if (i > 0 && i % 16 == 0) {
            hexPreview += "\n";
        } else if (i > 0 && i % 8 == 0) {
            hexPreview += "  ";
        } else if (i > 0) {
            hexPreview += " ";
        }
        hexPreview += QString("%1").arg(static_cast<uint8_t>(fileData[i]), 2, 16, QChar('0')).toUpper();
    }
    hexItem->setText(1, hexPreview);
}

void BytecodeAnalysisPane::addAnalysisItem(const QString& property, const QString& value, QTreeWidgetItem* parent)
{
    QTreeWidgetItem* item;
    if (parent) {
        item = new QTreeWidgetItem(parent);
    } else {
        item = new QTreeWidgetItem(bytecode_tree_);
    }
    
    item->setText(0, property);
    item->setText(1, value);
}