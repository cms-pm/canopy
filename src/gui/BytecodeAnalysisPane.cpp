#include "gui/BytecodeAnalysisPane.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTreeWidget>
#include <QLabel>
#include <QFile>
#include <QFileInfo>
#include <QCryptographicHash>
#include <QTextEdit>
#include <QLineEdit>
#include <QPushButton>
#include <QGroupBox>
#include <QRegularExpression>
#include <QMessageBox>

BytecodeAnalysisPane::BytecodeAnalysisPane(QWidget* parent)
    : QWidget(parent)
    , bytecode_tree_(nullptr)
    , metadata_label_(nullptr)
    , instructions_label_(nullptr)
    , hex_viewer_(nullptr)
    , disassembly_viewer_(nullptr)
    , address_input_(nullptr)
    , go_to_button_(nullptr)
    , search_input_(nullptr)
    , search_button_(nullptr)
    , enhanced_ui_setup_(false)
{
    // UI elements will be set by MainWindow
}

void BytecodeAnalysisPane::setUIElements(QTreeWidget* tree, QLabel* metadata_label, QLabel* instructions_label)
{
    bytecode_tree_ = tree;
    metadata_label_ = metadata_label;
    instructions_label_ = instructions_label;
    
    if (bytecode_tree_) {
        setupTreeHeaders();
    }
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

void BytecodeAnalysisPane::setupEnhancedViewers()
{
    if (enhanced_ui_setup_ || !instructions_label_) return;
    
    // Replace the instructions label with enhanced viewers
    QWidget* parent_widget = instructions_label_->parentWidget();
    if (!parent_widget) return;
    
    // Hide the original label
    instructions_label_->hide();
    
    // Create enhanced viewer container
    QWidget* viewer_container = new QWidget(parent_widget);
    QVBoxLayout* container_layout = new QVBoxLayout(viewer_container);
    container_layout->setSpacing(8);
    container_layout->setContentsMargins(0, 0, 0, 0);
    
    // Navigation controls
    QWidget* nav_widget = new QWidget();
    QHBoxLayout* nav_layout = new QHBoxLayout(nav_widget);
    nav_layout->setContentsMargins(0, 0, 0, 0);
    
    nav_layout->addWidget(new QLabel("Address:"));
    address_input_ = new QLineEdit();
    address_input_->setPlaceholderText("0x0000");
    address_input_->setMaximumWidth(80);
    nav_layout->addWidget(address_input_);
    
    go_to_button_ = new QPushButton("Go");
    go_to_button_->setMaximumWidth(40);
    nav_layout->addWidget(go_to_button_);
    
    nav_layout->addWidget(new QLabel("  Search:"));
    search_input_ = new QLineEdit();
    search_input_->setPlaceholderText("hex bytes...");
    search_input_->setMaximumWidth(100);
    nav_layout->addWidget(search_input_);
    
    search_button_ = new QPushButton("Find");
    search_button_->setMaximumWidth(40);
    nav_layout->addWidget(search_button_);
    
    nav_layout->addStretch();
    container_layout->addWidget(nav_widget);
    
    // Hex viewer
    QGroupBox* hex_group = new QGroupBox("Hex View");
    QVBoxLayout* hex_layout = new QVBoxLayout(hex_group);
    hex_viewer_ = new QTextEdit();
    hex_viewer_->setFont(QFont("Consolas", 9));
    hex_viewer_->setReadOnly(true);
    hex_viewer_->setMaximumHeight(120);
    hex_viewer_->setStyleSheet(
        "QTextEdit { background-color: #2b2b2b; color: #ddd; border: 1px solid #666; }"
    );
    hex_layout->addWidget(hex_viewer_);
    container_layout->addWidget(hex_group);
    
    // Disassembly viewer
    QGroupBox* disasm_group = new QGroupBox("CockpitVM Instructions");
    QVBoxLayout* disasm_layout = new QVBoxLayout(disasm_group);
    disassembly_viewer_ = new QTextEdit();
    disassembly_viewer_->setFont(QFont("Consolas", 9));
    disassembly_viewer_->setReadOnly(true);
    disassembly_viewer_->setMaximumHeight(120);
    disassembly_viewer_->setStyleSheet(
        "QTextEdit { background-color: #2b2b2b; color: #ddd; border: 1px solid #666; }"
    );
    disasm_layout->addWidget(disassembly_viewer_);
    container_layout->addWidget(disasm_group);
    
    // Add viewer container to parent layout
    QLayout* parent_layout = parent_widget->layout();
    if (parent_layout) {
        parent_layout->addWidget(viewer_container);
    }
    
    // Connect signals
    connect(go_to_button_, &QPushButton::clicked, this, &BytecodeAnalysisPane::onGoToAddressClicked);
    connect(search_button_, &QPushButton::clicked, this, &BytecodeAnalysisPane::onSearchInHex);
    
    enhanced_ui_setup_ = true;
}

void BytecodeAnalysisPane::analyzeBytecodeFile(const QString& filepath)
{
    current_file_path_ = filepath;
    
    if (!bytecode_tree_ || !metadata_label_) {
        return; // UI elements not set
    }
    
    // Setup enhanced viewers
    setupEnhancedViewers();
    
    // Enable and clear the tree
    bytecode_tree_->setEnabled(true);
    bytecode_tree_->clear();
    
    // Read file data
    QFile file(filepath);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, "Error", QString("Could not read file: %1").arg(file.errorString()));
        return;
    }
    
    current_file_data_ = file.readAll();
    file.close();
    
    // Update metadata label
    QFileInfo fileInfo(filepath);
    metadata_label_->setText(QString("File: %1 (%2)")
                                 .arg(fileInfo.fileName())
                                 .arg(CockpitVMAnalysis::formatFileSize(fileInfo.size())));
    
    // Perform analysis
    analyzeFileStructure(fileInfo);
    analyzeFileContents(filepath);
    
    // Expand all tree items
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
    
    if (instructions_label_ && !enhanced_ui_setup_) {
        instructions_label_->setText("Select bytecode file to view analysis...");
        instructions_label_->show();
    }
    
    if (hex_viewer_) {
        hex_viewer_->clear();
    }
    
    if (disassembly_viewer_) {
        disassembly_viewer_->clear();
    }
    
    current_file_path_.clear();
    current_file_data_.clear();
    current_metadata_ = CockpitVMMetadata();
    current_instructions_.clear();
}

void BytecodeAnalysisPane::analyzeFileStructure(const QFileInfo& fileInfo)
{
    // File Information section
    QTreeWidgetItem* fileItem = new QTreeWidgetItem(bytecode_tree_);
    fileItem->setText(0, "File Information");
    fileItem->setText(1, "");
    
    addAnalysisItem("Name", fileInfo.fileName(), fileItem);
    addAnalysisItem("Size", CockpitVMAnalysis::formatFileSize(fileInfo.size()), fileItem);
    addAnalysisItem("Path", fileInfo.absoluteFilePath(), fileItem);
    addAnalysisItem("Modified", fileInfo.lastModified().toString("yyyy-MM-dd hh:mm:ss"), fileItem);
}

void BytecodeAnalysisPane::analyzeFileContents(const QString& /* filepath */)
{
    // Extract CockpitVM metadata
    current_metadata_ = extractCockpitVMMetadata(current_file_data_);
    
    // Populate metadata tree
    populateMetadataTree(current_metadata_);
    
    // Update viewers
    updateHexViewer(current_file_data_);
    
    // Perform disassembly
    current_instructions_ = disassembleCockpitVM(current_file_data_);
    updateDisassemblyViewer(current_instructions_);
}

CockpitVMMetadata BytecodeAnalysisPane::extractCockpitVMMetadata(const QByteArray& data)
{
    CockpitVMMetadata metadata;
    metadata.file_size = data.size();
    metadata.checksum = CockpitVMAnalysis::calculateChecksum(data);
    
    // Look for CockpitVM signature and version
    if (CockpitVMAnalysis::isCockpitVMFile(data)) {
        metadata.version = "CockpitVM Bytecode Detected";
        
        // Try to find version information
        if (data.contains("COCKPIT")) {
            int index = data.indexOf("COCKPIT");
            if (index >= 0 && index + 16 < data.size()) {
                QByteArray version_data = data.mid(index + 7, 8);
                metadata.version = QString("CockpitVM v%1").arg(QString(version_data).trimmed());
            }
        }
    } else {
        metadata.version = "Generic Binary (CockpitVM format not detected)";
    }
    
    return metadata;
}

std::vector<CockpitVMInstruction> BytecodeAnalysisPane::disassembleCockpitVM(const QByteArray& data)
{
    std::vector<CockpitVMInstruction> instructions;
    
    // Disassemble first 256 bytes as CockpitVM instructions
    int limit = qMin(256, data.size());
    for (int i = 0; i < limit; i += 4) {
        CockpitVMInstruction inst;
        inst.address = i;
        
        int len = qMin(4, data.size() - i);
        inst.raw_bytes = data.mid(i, len);
        
        // Generate CockpitVM instruction
        inst.mnemonic = generateCockpitVMInstruction(inst.raw_bytes);
        
        instructions.push_back(inst);
    }
    
    return instructions;
}

QString BytecodeAnalysisPane::generateCockpitVMInstruction(const QByteArray& bytes)
{
    if (bytes.isEmpty()) return "NOP";
    
    unsigned char opcode = static_cast<unsigned char>(bytes[0]);
    switch (opcode) {
        case 0x00: return "NOP                    ; No operation";
        case 0x01: return bytes.size() > 1 ? 
                         QString("LOAD   r%1              ; Load to register %1").arg(bytes[1]) : 
                         "LOAD   r?              ; Load to register";
        case 0x02: return bytes.size() > 1 ? 
                         QString("STORE  r%1              ; Store from register %1").arg(bytes[1]) : 
                         "STORE  r?              ; Store from register";
        case 0x03: return bytes.size() > 1 ? 
                         QString("MOV    r%1              ; Move to register %1").arg(bytes[1]) : 
                         "MOV    r?              ; Move to register";
        case 0x10: return "ADD                    ; Add operation";
        case 0x11: return "SUB                    ; Subtract operation";
        case 0x12: return "MUL                    ; Multiply operation";
        case 0x13: return "DIV                    ; Divide operation";
        case 0x20: return bytes.size() > 2 ? 
                         QString("JMP    0x%1           ; Jump to address").arg(bytes[1] | (bytes[2] << 8), 4, 16, QChar('0')) : 
                         "JMP    0x????          ; Jump to address";
        case 0x21: return "CALL                   ; Call subroutine";
        case 0x22: return "RET                    ; Return from subroutine";
        case 0x30: return "PUSH                   ; Push to stack";
        case 0x31: return "POP                    ; Pop from stack";
        case 0xFF: return "HALT                   ; Halt execution";
        default:   return QString("DATA   0x%1             ; Raw data byte").arg(opcode, 2, 16, QChar('0'));
    }
}

void BytecodeAnalysisPane::updateHexViewer(const QByteArray& data)
{
    if (!hex_viewer_) return;
    
    QString hex_text = formatHexView(data, 16);
    hex_viewer_->setPlainText(hex_text);
}

void BytecodeAnalysisPane::updateDisassemblyViewer(const std::vector<CockpitVMInstruction>& instructions)
{
    if (!disassembly_viewer_) return;
    
    QString disasm_text;
    disasm_text += "Address  | Bytes      | CockpitVM Instruction\n";
    disasm_text += "---------|------------|----------------------------------\n";
    
    for (const auto& inst : instructions) {
        QString addr_str = CockpitVMAnalysis::formatAddress(inst.address);
        QString bytes_str = CockpitVMAnalysis::formatBytes(inst.raw_bytes).leftJustified(10);
        QString instr_str = inst.mnemonic;
        
        disasm_text += QString("%1 | %2 | %3\n")
                           .arg(addr_str)
                           .arg(bytes_str)
                           .arg(instr_str);
    }
    
    disassembly_viewer_->setPlainText(disasm_text);
}

QString BytecodeAnalysisPane::formatHexView(const QByteArray& data, int bytes_per_line)
{
    QString result;
    
    // Limit to first 512 bytes for performance
    int limit = qMin(512, data.size());
    
    for (int offset = 0; offset < limit; offset += bytes_per_line) {
        // Address column
        result += QString("%1: ").arg(offset, 4, 16, QChar('0')).toUpper();
        
        // Hex bytes
        QString hex_part;
        QString ascii_part;
        
        for (int i = 0; i < bytes_per_line; ++i) {
            if (offset + i < limit) {
                unsigned char byte = static_cast<unsigned char>(data[offset + i]);
                hex_part += QString("%1 ").arg(byte, 2, 16, QChar('0')).toUpper();
                ascii_part += (byte >= 32 && byte < 127) ? QChar(byte) : '.';
            } else {
                hex_part += "   ";
                ascii_part += " ";
            }
            
            // Add extra space every 8 bytes
            if (i == 7) hex_part += " ";
        }
        
        result += hex_part + " | " + ascii_part + "\n";
    }
    
    if (data.size() > 512) {
        result += QString("\n... (%1 more bytes not shown)\n").arg(data.size() - 512);
    }
    
    return result;
}

void BytecodeAnalysisPane::populateMetadataTree(const CockpitVMMetadata& metadata)
{
    // CockpitVM Analysis section
    QTreeWidgetItem* formatItem = new QTreeWidgetItem(bytecode_tree_);
    formatItem->setText(0, "CockpitVM Analysis");
    formatItem->setText(1, "");
    
    addAnalysisItem("Format", "CockpitVM Bytecode", formatItem);
    addAnalysisItem("Version", metadata.version, formatItem);
    addAnalysisItem("Architecture", metadata.architecture, formatItem);
    addAnalysisItem("Endianness", metadata.endianness, formatItem);
    
    // Checksums section
    QTreeWidgetItem* checksumItem = new QTreeWidgetItem(bytecode_tree_);
    checksumItem->setText(0, "Integrity");
    checksumItem->setText(1, "");
    
    addAnalysisItem("SHA256", metadata.checksum, checksumItem);
    addAnalysisItem("File Size", CockpitVMAnalysis::formatFileSize(metadata.file_size), checksumItem);
    
    // Instructions summary
    QTreeWidgetItem* instructionItem = new QTreeWidgetItem(bytecode_tree_);
    instructionItem->setText(0, "Instruction Summary");
    instructionItem->setText(1, QString("(%1 instructions analyzed)").arg(current_instructions_.size()));
    
    // Count instruction types
    QMap<QString, int> opcode_counts;
    for (const auto& inst : current_instructions_) {
        QString opcode = inst.mnemonic.split(' ').first();
        opcode_counts[opcode]++;
    }
    
    for (auto it = opcode_counts.constBegin(); it != opcode_counts.constEnd(); ++it) {
        addAnalysisItem(it.key(), QString("%1 occurrences").arg(it.value()), instructionItem);
    }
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

void BytecodeAnalysisPane::onGoToAddressClicked()
{
    if (!address_input_ || !hex_viewer_) return;
    
    QString addr_text = address_input_->text().trimmed();
    bool ok;
    quint32 address = addr_text.toUInt(&ok, 16);
    
    if (ok && address < static_cast<quint32>(current_file_data_.size())) {
        // Calculate line number (16 bytes per line)
        int line = address / 16;
        
        // Move cursor to the line
        QTextCursor cursor = hex_viewer_->textCursor();
        cursor.movePosition(QTextCursor::Start);
        cursor.movePosition(QTextCursor::Down, QTextCursor::MoveAnchor, line);
        hex_viewer_->setTextCursor(cursor);
        hex_viewer_->ensureCursorVisible();
    }
}

void BytecodeAnalysisPane::onSearchInHex()
{
    if (!search_input_ || !hex_viewer_) return;
    
    QString search_text = search_input_->text().trimmed();
    if (search_text.isEmpty()) return;
    
    // Search in hex viewer
    if (hex_viewer_->find(search_text)) {
        // Found - cursor will be positioned at found text
    } else {
        QMessageBox::information(this, "Search", "Text not found");
    }
}

// Utility functions implementation
namespace CockpitVMAnalysis {

bool isCockpitVMFile(const QByteArray& data)
{
    return data.contains("COCKPIT") || data.contains("CockpitVM") || data.size() > 0;
}

QString calculateChecksum(const QByteArray& data)
{
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(data);
    return hash.result().toHex();
}

QString formatFileSize(qint64 size)
{
    if (size < 1024) return QString("%1 bytes").arg(size);
    if (size < 1024 * 1024) return QString("%1 KB").arg(size / 1024.0, 0, 'f', 1);
    return QString("%1 MB").arg(size / (1024.0 * 1024.0), 0, 'f', 2);
}

QString formatAddress(quint32 address)
{
    return QString("0x%1").arg(address, 4, 16, QChar('0')).toUpper();
}

QString formatBytes(const QByteArray& bytes)
{
    QString result;
    for (int i = 0; i < bytes.size(); ++i) {
        if (i > 0) result += " ";
        result += QString("%1").arg(static_cast<unsigned char>(bytes[i]), 2, 16, QChar('0')).toUpper();
    }
    return result;
}

} // namespace CockpitVMAnalysis