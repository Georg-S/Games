#include "SettingsDialog.hpp"

#include <QIntValidator>
#include <QSettings>

SettingsDialog::SettingsDialog(QWidget* parent) : QDialog(parent), m_ui(std::make_unique<Ui::SettingsDialog>())
{
	m_ui->setupUi(this);
	m_ui->portEdit->setValidator(new QIntValidator(0, 65535, this));
}

QString SettingsDialog::getHost() const
{
	return m_ui->hostEdit->text();
}

int SettingsDialog::getPort() const
{
	return m_ui->portEdit->text().toInt();
}

bool SettingsDialog::getConnectOnStart() const
{
	return m_ui->connectOnStartCheckBox->isChecked();
}

void SettingsDialog::loadSettings(const QString& filePath)
{
	QSettings settings(filePath, QSettings::IniFormat);

	m_ui->hostEdit->setText(settings.value("connection/host", m_ui->hostEdit->text()).toString());
	m_ui->portEdit->setText(QString::number(settings.value("connection/port", m_ui->portEdit->text()).toInt()));
	m_ui->connectOnStartCheckBox->setChecked(settings.value("connection/connectOnStart", m_ui->connectOnStartCheckBox->isChecked()).toBool());
}

void SettingsDialog::saveSettings(const QString& filePath)
{
	QSettings settings(filePath, QSettings::IniFormat);

	settings.setValue("connection/host", getHost());
	settings.setValue("connection/port", getPort());
	settings.setValue("connection/connectOnStart", getConnectOnStart());
}