#include "LoginDialog.hpp"

#include <QCheckBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>

LoginDialog::LoginDialog(QWidget* parent)
	: QDialog(parent)
{
	setWindowTitle(tr("Sign In"));
	setModal(true);
	setMinimumWidth(340);

	auto* rootLayout = new QVBoxLayout(this);

	m_tabs = new QTabWidget(this);

	// --- Login tab ---
	auto* loginPage = new QWidget(this);
	auto* loginLayout = new QVBoxLayout(loginPage);
	auto* loginForm = new QFormLayout();
	m_loginUserEdit = new QLineEdit(loginPage);
	m_loginPassEdit = new QLineEdit(loginPage);
	m_loginPassEdit->setEchoMode(QLineEdit::Password);
	m_rememberCheckBox = new QCheckBox(tr("Remember username"), loginPage);
	loginForm->addRow(tr("Username:"), m_loginUserEdit);
	loginForm->addRow(tr("Password:"), m_loginPassEdit);
	loginForm->addRow(QString(), m_rememberCheckBox);
	loginLayout->addLayout(loginForm);

	m_loginButton = new QPushButton(tr("Login"), loginPage);
	m_loginButton->setDefault(true);
	loginLayout->addWidget(m_loginButton);
	m_tabs->addTab(loginPage, tr("Login"));

	// --- Register tab ---
	auto* regPage = new QWidget(this);
	auto* regLayout = new QVBoxLayout(regPage);
	auto* regForm = new QFormLayout();
	m_regUserEdit = new QLineEdit(regPage);
	m_regPassEdit = new QLineEdit(regPage);
	m_regPassEdit->setEchoMode(QLineEdit::Password);
	m_regConfirmEdit = new QLineEdit(regPage);
	m_regConfirmEdit->setEchoMode(QLineEdit::Password);
	regForm->addRow(tr("Username:"), m_regUserEdit);
	regForm->addRow(tr("Password:"), m_regPassEdit);
	regForm->addRow(tr("Confirm password:"), m_regConfirmEdit);
	regLayout->addLayout(regForm);

	m_registerButton = new QPushButton(tr("Create Account"), regPage);
	regLayout->addWidget(m_registerButton);
	m_tabs->addTab(regPage, tr("Register"));

	rootLayout->addWidget(m_tabs);

	m_errorLabel = new QLabel(this);
	m_errorLabel->setWordWrap(true);
	m_errorLabel->setStyleSheet("color: #d9534f;");
	m_errorLabel->hide();
	rootLayout->addWidget(m_errorLabel);

	auto* bottomRow = new QHBoxLayout();
	bottomRow->addStretch();
	auto* cancelButton = new QPushButton(tr("Cancel"), this);
	bottomRow->addWidget(cancelButton);
	rootLayout->addLayout(bottomRow);

	connect(m_loginButton, &QPushButton::clicked, this, &LoginDialog::submitLogin);
	connect(m_loginPassEdit, &QLineEdit::returnPressed, this, &LoginDialog::submitLogin);
	connect(m_registerButton, &QPushButton::clicked, this, &LoginDialog::submitRegister);
	connect(m_regConfirmEdit, &QLineEdit::returnPressed, this, &LoginDialog::submitRegister);
	connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
	connect(m_tabs, &QTabWidget::currentChanged, this, [this](int)
	{
		m_errorLabel->hide();
	});

	adjustSize();
}

void LoginDialog::setRememberedUsername(const QString& username, bool remember)
{
	m_rememberCheckBox->setChecked(remember);
	if (remember)
	{
		m_loginUserEdit->setText(username);
		if (!username.isEmpty())
			m_loginPassEdit->setFocus();
	}
	else
	{
		m_loginUserEdit->clear();
	}
}

QString LoginDialog::username() const
{
	return (m_tabs->currentIndex() == 0)
		? m_loginUserEdit->text().trimmed()
		: m_regUserEdit->text().trimmed();
}

bool LoginDialog::rememberUsername() const
{
	return m_rememberCheckBox->isChecked();
}

void LoginDialog::setBusy(bool busy)
{
	m_tabs->setEnabled(!busy);
	m_loginButton->setEnabled(!busy);
	m_registerButton->setEnabled(!busy);
}

void LoginDialog::showError(const QString& message)
{
	m_errorLabel->setText(message);
	m_errorLabel->setVisible(!message.isEmpty());
}

void LoginDialog::clearPasswords()
{
	m_loginPassEdit->clear();
	m_regPassEdit->clear();
	m_regConfirmEdit->clear();
}

void LoginDialog::submitLogin()
{
	const QString user = m_loginUserEdit->text().trimmed();
	const QString pass = m_loginPassEdit->text();
	if (user.isEmpty() || pass.isEmpty())
	{
		showError(tr("Please enter both username and password."));

		return;
	}

	m_errorLabel->hide();
	setBusy(true);
	emit loginRequested(user, pass);
}

void LoginDialog::submitRegister()
{
	const QString user = m_regUserEdit->text().trimmed();
	const QString pass = m_regPassEdit->text();
	const QString confirm = m_regConfirmEdit->text();

	if (user.isEmpty() || pass.isEmpty())
	{
		showError(tr("Please enter a username and password."));

		return;
	}
	if (pass != confirm)
	{
		showError(tr("Passwords do not match."));

		return;
	}

	m_errorLabel->hide();
	setBusy(true);
	emit registerRequested(user, pass);
}
