#pragma once

#include <QWidget>
#include <QScrollArea>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QString>
#include <QMap>
#include <memory>

struct AdvancedDeviceInfo {
    QString port_name;
    QString firmware_version;
    QString hardware_version;
    QString serial_number;
    QString device_type;
    QString manufacturer;
    qint32 baud_rate;
    QString capabilities;
    QMap<QString, QString> extended_properties;
};

class DeviceInformationPane : public QWidget
{
    Q_OBJECT

public:
    explicit DeviceInformationPane(QWidget* parent = nullptr);
    ~DeviceInformationPane() = default;

    void queryDeviceInfo(const QString& port);
    void displayDeviceInfo(const AdvancedDeviceInfo& info);
    void clearDeviceInfo();

    void setQueryButtonEnabled(bool enabled);
    void updatePortLabel(const QString& port);

private slots:
    void onQueryButtonClicked();

signals:
    void queryRequested(const QString& port);

private:
    void setupInfoLayout();
    void addInfoField(const QString& label, const QString& value);
    void clearInfoFields();

private:
    QScrollArea* scroll_area_;
    QWidget* scroll_content_;
    QFormLayout* form_layout_;
    QLabel* port_label_;
    QPushButton* query_button_;
    QLabel* placeholder_label_;
    
    QString current_port_;
    std::vector<std::pair<QLabel*, QLabel*>> info_fields_;
};