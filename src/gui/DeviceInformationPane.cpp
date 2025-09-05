#include "gui/DeviceInformationPane.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QScrollArea>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>

DeviceInformationPane::DeviceInformationPane(QWidget* parent)
    : QWidget(parent)
    , scroll_area_(nullptr)
    , scroll_content_(nullptr)
    , form_layout_(nullptr)
    , port_label_(nullptr)
    , query_button_(nullptr)
    , placeholder_label_(nullptr)
{
    // Note: The UI elements are created by the .ui file
    // We need to find them using findChild once the UI is set up
}

void DeviceInformationPane::setupInfoLayout()
{
    if (!scroll_area_) return;
    
    // Get the scroll area content widget
    scroll_content_ = scroll_area_->widget();
    if (!scroll_content_) return;
    
    // Find the form layout
    form_layout_ = scroll_content_->findChild<QFormLayout*>("deviceInfoFormLayout");
    if (!form_layout_) return;
    
    // Remove placeholder if it exists
    if (placeholder_label_) {
        form_layout_->removeWidget(placeholder_label_);
        placeholder_label_->hide();
    }
}

void DeviceInformationPane::queryDeviceInfo(const QString& port)
{
    current_port_ = port;
    updatePortLabel(port);
    
    // Emit signal to request device query
    emit queryRequested(port);
}

void DeviceInformationPane::displayDeviceInfo(const AdvancedDeviceInfo& info)
{
    if (!port_label_ || !query_button_ || !scroll_area_) {
        // Find UI elements created by the .ui file
        port_label_ = findChild<QLabel*>("devicePortLabel");
        query_button_ = findChild<QPushButton*>("queryDeviceButton");
        scroll_area_ = findChild<QScrollArea*>("deviceInfoScrollArea");
        placeholder_label_ = findChild<QLabel*>("deviceInfoPlaceholderLabel");
        
        if (query_button_) {
            connect(query_button_, &QPushButton::clicked,
                    this, &DeviceInformationPane::onQueryButtonClicked);
        }
    }
    
    if (!scroll_area_) {
        return; // UI elements not found
    }
    
    setupInfoLayout();
    clearInfoFields();
    
    // Add device information fields
    addInfoField("Port Name", info.port_name);
    addInfoField("Device Type", info.device_type);
    addInfoField("Firmware Version", info.firmware_version);
    addInfoField("Hardware Version", info.hardware_version);
    addInfoField("Serial Number", info.serial_number);
    addInfoField("Manufacturer", info.manufacturer);
    addInfoField("Baud Rate", QString("%1 bps").arg(info.baud_rate));
    addInfoField("Capabilities", info.capabilities);
    
    // Add extended properties
    if (!info.extended_properties.isEmpty()) {
        // Add separator
        QFrame* separator = new QFrame();
        separator->setFrameShape(QFrame::HLine);
        separator->setFrameShadow(QFrame::Sunken);
        separator->setStyleSheet("QFrame { color: #666; }");
        form_layout_->addRow(separator);
        
        for (auto it = info.extended_properties.constBegin(); 
             it != info.extended_properties.constEnd(); ++it) {
            addInfoField(it.key(), it.value());
        }
    }
    
    // Update scroll area content size
    scroll_content_->adjustSize();
}

void DeviceInformationPane::clearDeviceInfo()
{
    if (port_label_) {
        port_label_->setText("Port: Not selected");
    }
    
    if (query_button_) {
        query_button_->setEnabled(false);
    }
    
    if (placeholder_label_) {
        placeholder_label_->setText("Select device to view hardware information...");
        placeholder_label_->show();
    }
    
    clearInfoFields();
    current_port_.clear();
}

void DeviceInformationPane::setQueryButtonEnabled(bool enabled)
{
    if (query_button_) {
        query_button_->setEnabled(enabled);
    }
}

void DeviceInformationPane::updatePortLabel(const QString& port)
{
    if (port_label_) {
        if (port.isEmpty()) {
            port_label_->setText("Port: Not selected");
        } else {
            port_label_->setText(QString("Port: %1").arg(port));
        }
    }
    current_port_ = port;
}

void DeviceInformationPane::onQueryButtonClicked()
{
    if (!current_port_.isEmpty()) {
        queryDeviceInfo(current_port_);
    }
}

void DeviceInformationPane::addInfoField(const QString& label, const QString& value)
{
    if (!form_layout_) return;
    
    QLabel* labelWidget = new QLabel(label + ":");
    labelWidget->setStyleSheet("QLabel { font-weight: bold; color: #ddd; }");
    
    QLabel* valueWidget = new QLabel(value.isEmpty() ? "N/A" : value);
    valueWidget->setStyleSheet("QLabel { color: #ccc; }");
    valueWidget->setWordWrap(true);
    valueWidget->setTextInteractionFlags(Qt::TextSelectableByMouse);
    
    form_layout_->addRow(labelWidget, valueWidget);
    
    // Store field references for cleanup
    info_fields_.push_back(std::make_pair(labelWidget, valueWidget));
}

void DeviceInformationPane::clearInfoFields()
{
    // Remove all dynamic fields
    for (const auto& field : info_fields_) {
        if (form_layout_) {
            form_layout_->removeWidget(field.first);
            form_layout_->removeWidget(field.second);
        }
        field.first->deleteLater();
        field.second->deleteLater();
    }
    info_fields_.clear();
    
    // Also remove any separators that might exist
    if (form_layout_) {
        while (form_layout_->count() > (placeholder_label_ && placeholder_label_->isVisible() ? 1 : 0)) {
            QLayoutItem* item = form_layout_->takeAt(placeholder_label_ && placeholder_label_->isVisible() ? 1 : 0);
            if (item) {
                if (item->widget()) {
                    item->widget()->deleteLater();
                }
                delete item;
            }
        }
    }
}