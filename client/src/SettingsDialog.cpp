#include "SettingsDialog.hpp"

SettingsDialog::SettingsDialog(QWidget* parent) : QDialog(parent), m_ui(std::make_unique<Ui::SettingsDialog>())
{
	m_ui->setupUi(this);
}