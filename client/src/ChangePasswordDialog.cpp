#include "ChangePasswordDialog.hpp"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

ChangePasswordDialog::ChangePasswordDialog(QWidget* parent)
	: QDialog(parent)
{
	setWindowTitle(tr("Change Password"));
	setModal(true);
	setMinimumWidth(340);

	auto* rootLayout = new QVBoxLayout(this);
	auto* form = new QFormLayout();

	m_currentEdit = new QLineEdit(this);
	m_currentEdit->setEchoMode(QLineEdit::Password);
	m_newEdit = new QLineEdit(this);
	m_newEdit->setEchoMode(QLineEdit::Password);
	m_confirmEdit = new QLineEdit(this);
	m_confirmEdit->setEchoMode(QLineEdit::Password);

	form->addRow(tr("Current password:"), m_currentEdit);
	form->addRow(tr("New password:"), m_newEdit);
	form->addRow(tr("Confirm new password:"), m_confirmEdit);
	rootLayout->addLayout(form);

	m_errorLabel = new QLabel(this);
	m_errorLabel->setWordWrap(true);
	m_errorLabel->setStyleSheet("color: #d9534f;");
	m_errorLabel->hide();
	rootLayout->addWidget(m_errorLabel);

	auto* buttons = new QHBoxLayout();
	buttons->addStretch();
	m_submitButton = new QPushButton(tr("Change Password"), this);
	m_submitButton->setDefault(true);
	auto* cancelButton = new QPushButton(tr("Cancel"), this);
	buttons->addWidget(m_submitButton);
	buttons->addWidget(cancelButton);
	rootLayout->addLayout(buttons);

	connect(m_submitButton, &QPushButton::clicked, this, &ChangePasswordDialog::submit);
	connect(m_confirmEdit, &QLineEdit::returnPressed, this, &ChangePasswordDialog::submit);
	connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);

	adjustSize();
}

void ChangePasswordDialog::setBusy(bool busy)
{
	m_currentEdit->setEnabled(!busy);
	m_newEdit->setEnabled(!busy);
	m_confirmEdit->setEnabled(!busy);
	m_submitButton->setEnabled(!busy);
}

void ChangePasswordDialog::showError(const QString& message)
{
	m_errorLabel->setText(message);
	m_errorLabel->setVisible(!message.isEmpty());
}

void ChangePasswordDialog::clearFields()
{
	m_currentEdit->clear();
	m_newEdit->clear();
	m_confirmEdit->clear();
	m_errorLabel->hide();
	setBusy(false);
}

void ChangePasswordDialog::submit()
{
	const QString current = m_currentEdit->text();
	const QString next = m_newEdit->text();
	const QString confirm = m_confirmEdit->text();

	if (current.isEmpty() || next.isEmpty())
	{
		showError(tr("Please fill in all fields."));

		return;
	}
	if (next != confirm)
	{
		showError(tr("New passwords do not match."));

		return;
	}

	m_errorLabel->hide();
	setBusy(true);
	emit changePasswordRequested(current, next);
}
