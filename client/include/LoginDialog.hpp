#pragma once

#include <QDialog>
#include <QString>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTabWidget;

/// Modal dialog for logging into an existing account or registering a new one.
/// Remembers only the username (never the password) when opted in.
class LoginDialog : public QDialog
{
	Q_OBJECT
public:
	explicit LoginDialog(QWidget* parent = nullptr);

	void setRememberedUsername(const QString& username, bool remember);
	QString username() const;
	bool rememberUsername() const;

	void setBusy(bool busy);
	void showError(const QString& message);
	void clearPasswords();

signals:
	void loginRequested(const QString& username, const QString& password);
	void registerRequested(const QString& username, const QString& password);

private:
	void submitLogin();
	void submitRegister();

	QTabWidget* m_tabs = nullptr;
	QLineEdit* m_loginUserEdit = nullptr;
	QLineEdit* m_loginPassEdit = nullptr;
	QCheckBox* m_rememberCheckBox = nullptr;
	QPushButton* m_loginButton = nullptr;

	QLineEdit* m_regUserEdit = nullptr;
	QLineEdit* m_regPassEdit = nullptr;
	QLineEdit* m_regConfirmEdit = nullptr;
	QPushButton* m_registerButton = nullptr;

	QLabel* m_errorLabel = nullptr;
};
