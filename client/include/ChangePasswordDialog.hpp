#pragma once

#include <QDialog>
#include <QString>

class QLabel;
class QLineEdit;
class QPushButton;

/// Modal dialog allowing an authenticated user to change their password.
class ChangePasswordDialog : public QDialog
{
	Q_OBJECT
public:
	explicit ChangePasswordDialog(QWidget* parent = nullptr);

	void setBusy(bool busy);
	void showError(const QString& message);
	void clearFields();

signals:
	void changePasswordRequested(const QString& currentPassword, const QString& newPassword);

private:
	void submit();

	QLineEdit* m_currentEdit = nullptr;
	QLineEdit* m_newEdit = nullptr;
	QLineEdit* m_confirmEdit = nullptr;
	QPushButton* m_submitButton = nullptr;
	QLabel* m_errorLabel = nullptr;
};
