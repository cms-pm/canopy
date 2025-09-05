#pragma once

#include <QWidget>
#include <QTreeWidget>
#include <QLabel>
#include <QString>
#include <QFileInfo>
#include <QTextEdit>
#include <QLineEdit>
#include <QPushButton>
#include <memory>
#include <vector>

struct CockpitVMMetadata {
    qint64 file_size = 0;
    QString checksum;
    QString version;
    QString architecture = "CockpitVM";
    QString endianness = "Little Endian";
    std::vector<std::pair<QString, QString>> instructions;
};

struct CockpitVMInstruction {
    quint32 address;
    QByteArray raw_bytes;
    QString mnemonic;
    QString operands;
};

class BytecodeAnalysisPane : public QWidget
{
    Q_OBJECT

public:
    explicit BytecodeAnalysisPane(QWidget* parent = nullptr);
    ~BytecodeAnalysisPane() = default;

    void setUIElements(QTreeWidget* tree, QLabel* metadata_label, QLabel* instructions_label);
    void analyzeBytecodeFile(const QString& filepath);
    void clearAnalysis();

private slots:
    void onGoToAddressClicked();
    void onSearchInHex();

private:
    void setupTreeHeaders();
    void addAnalysisItem(const QString& property, const QString& value, QTreeWidgetItem* parent = nullptr);
    void analyzeFileStructure(const QFileInfo& fileInfo);
    void analyzeFileContents(const QString& filepath);
    
    // CockpitVM analysis
    CockpitVMMetadata extractCockpitVMMetadata(const QByteArray& data);
    std::vector<CockpitVMInstruction> disassembleCockpitVM(const QByteArray& data);
    QString generateCockpitVMInstruction(const QByteArray& bytes);
    
    // Enhanced viewers
    void setupEnhancedViewers();
    void updateHexViewer(const QByteArray& data);
    void updateDisassemblyViewer(const std::vector<CockpitVMInstruction>& instructions);
    QString formatHexView(const QByteArray& data, int bytes_per_line = 16);
    void populateMetadataTree(const CockpitVMMetadata& metadata);

private:
    // UI Elements from .ui file
    QTreeWidget* bytecode_tree_;
    QLabel* metadata_label_;
    QLabel* instructions_label_;
    
    // Enhanced UI elements (only if instructions_label_ is available)
    QTextEdit* hex_viewer_;
    QTextEdit* disassembly_viewer_;
    QLineEdit* address_input_;
    QPushButton* go_to_button_;
    QLineEdit* search_input_;
    QPushButton* search_button_;
    
    // Data
    QString current_file_path_;
    QByteArray current_file_data_;
    CockpitVMMetadata current_metadata_;
    std::vector<CockpitVMInstruction> current_instructions_;
    
    // UI state
    bool enhanced_ui_setup_;
};

// Utility functions
namespace CockpitVMAnalysis {
    bool isCockpitVMFile(const QByteArray& data);
    QString calculateChecksum(const QByteArray& data);
    QString formatFileSize(qint64 size);
    QString formatAddress(quint32 address);
    QString formatBytes(const QByteArray& bytes);
}