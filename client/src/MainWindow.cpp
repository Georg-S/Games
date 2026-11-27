#include "MainWindow.hpp"

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QMessageBox>
#include <QSettings>

#include "Theme.hpp"

MainWindow::MainWindow(QWidget* parent)
	: QMainWindow(parent)
	, m_ui(std::make_unique<Ui::MainWindow>())
{
	m_ui->setupUi(this);

	QMenu* fileMenu = m_ui->menubar->addMenu(tr("&File"));
	fileMenu->addAction(m_ui->actionSettings);
	fileMenu->addSeparator();
	fileMenu->addAction(m_ui->actionQuit);

	QMenu* accountMenu = m_ui->menubar->addMenu(tr("&Account"));
	m_actionConnect = accountMenu->addAction(tr("&Connect"));
	m_actionDisconnect = accountMenu->addAction(tr("&Disconnect"));
	accountMenu->addSeparator();
	m_actionChangePassword = accountMenu->addAction(tr("Change &Password..."));

	QMenu* helpMenu = m_ui->menubar->addMenu(tr("&Help"));
	helpMenu->addAction(m_ui->actionAbout);

	connect(m_ui->actionSettings, &QAction::triggered, this, [this]()
	{
		if (m_settingsDialog->exec() == QDialog::Accepted)
		{
			m_settingsDialog->saveSettings(m_settingsFilePath);
			applyTheme(m_settingsDialog->getTheme());
		}
	});
	connect(m_ui->actionQuit, &QAction::triggered, this, []()
	{
		QApplication::quit();
	});
	connect(m_ui->actionAbout, &QAction::triggered, this, [this]()
	{
		QMessageBox::about(this, tr("About Games"), tr("Games client"));
	});

	m_settingsDialog = std::make_unique<SettingsDialog>(this);
	m_loginDialog = std::make_unique<LoginDialog>(this);
	m_changePasswordDialog = std::make_unique<ChangePasswordDialog>(this);
	m_networkClient = std::make_unique<NetworkClient>(this);

	connect(m_actionConnect, &QAction::triggered, this, &MainWindow::openLoginDialog);
	connect(m_actionDisconnect, &QAction::triggered, this, [this]()
	{
		m_pendingAuthRequest.reset();
		m_networkClient->disconnectFromServer();
	});
	connect(m_actionChangePassword, &QAction::triggered, this, [this]()
	{
		m_changePasswordDialog->clearFields();
		m_changePasswordDialog->open();
	});

	connect(m_loginDialog.get(), &LoginDialog::loginRequested, this, [this](const QString& user, const QString& pass)
	{
		Games::AuthRequestMsg req;
		req.protocolVersion = Games::kProtocolVersion;
		req.isRegister = false;
		req.username = user.toStdString();
		req.password = pass.toStdString();
		submitAuthRequest(req);
	});
	connect(m_loginDialog.get(), &LoginDialog::registerRequested, this, [this](const QString& user, const QString& pass)
	{
		Games::AuthRequestMsg req;
		req.protocolVersion = Games::kProtocolVersion;
		req.isRegister = true;
		req.username = user.toStdString();
		req.password = pass.toStdString();
		submitAuthRequest(req);
	});
	connect(m_loginDialog.get(), &QDialog::rejected, this, [this]()
	{
		m_pendingAuthRequest.reset();
		if (m_loggedInUser.isEmpty() && m_networkClient->isConnected())
			m_networkClient->disconnectFromServer();
	});

	connect(m_changePasswordDialog.get(), &ChangePasswordDialog::changePasswordRequested, this,
		[this](const QString& currentPass, const QString& newPass)
		{
			m_networkClient->changePassword(currentPass.toStdString(), newPass.toStdString());
		});

	connect(m_networkClient.get(), &NetworkClient::connected, this, [this]()
	{
		updateAccountActions();
		if (m_pendingAuthRequest.has_value())
		{
			const auto req = std::move(*m_pendingAuthRequest);
			m_pendingAuthRequest.reset();
			m_networkClient->sendAuthRequest(req);
		}
	});
	connect(m_networkClient.get(), &NetworkClient::disconnected, this, [this]()
	{
		const bool wasLoggedIn = !m_loggedInUser.isEmpty();
		m_loggedInUser.clear();
		m_pendingAuthRequest.reset();

		if (m_changePasswordDialog->isVisible())
			m_changePasswordDialog->reject();

		// If the user is still typing in LoginDialog (e.g. idle timeout after a failed login attempt),
		// keep the dialog open so their next submit transparently reconnects.
		if (m_loginDialog->isVisible())
			m_loginDialog->setBusy(false);

		if (wasLoggedIn)
			m_ui->placeholderLabel->setText(tr("Disconnected from server."));
		updateAccountActions();
	});
	connect(m_networkClient.get(), &NetworkClient::connectionFailed, this, [this]()
	{
		m_loggedInUser.clear();
		m_pendingAuthRequest.reset();
		const QString err = tr("Unable to connect to %1:%2.")
			.arg(m_settingsDialog->getHost())
			.arg(m_settingsDialog->getPort());
		m_ui->placeholderLabel->setText(err);
		if (m_loginDialog->isVisible())
		{
			m_loginDialog->setBusy(false);
			m_loginDialog->showError(err);
		}
		updateAccountActions();
	});
	connect(m_networkClient.get(), &NetworkClient::errorOccurred, this, [this](const QString& err)
	{
		m_pendingAuthRequest.reset();
		const QString msg = tr("Connection error: %1").arg(err);
		m_ui->placeholderLabel->setText(msg);
		if (m_loginDialog->isVisible())
		{
			m_loginDialog->setBusy(false);
			m_loginDialog->showError(msg);
		}
		updateAccountActions();
	});

	connect(m_networkClient.get(), &NetworkClient::authResultReceived, this, [this](const Games::AuthResultMsg& msg)
	{
		m_pendingAuthRequest.reset();
		m_loginDialog->setBusy(false);
		if (!msg.success)
		{
			m_loginDialog->showError(QString::fromUtf8(msg.errorMessage.c_str()));

			return;
		}

		m_loggedInUser = QString::fromUtf8(msg.username.c_str());
		saveRememberedUsername(m_loggedInUser, m_loginDialog->rememberUsername());
		m_loginDialog->clearPasswords();
		m_loginDialog->accept();
		m_ui->placeholderLabel->setText(tr("Signed in as %1").arg(m_loggedInUser));
		updateAccountActions();
	});

	connect(m_networkClient.get(), &NetworkClient::kicked, this, [this](const Games::KickedMsg& msg)
	{
		QMessageBox::warning(
			this,
			tr("Disconnected"),
			QString::fromUtf8(msg.reason.c_str()));
	});

	connect(m_networkClient.get(), &NetworkClient::changePasswordResultReceived, this,
		[this](const Games::ChangePasswordResultMsg& msg)
		{
			m_changePasswordDialog->setBusy(false);
			if (!msg.success)
			{
				m_changePasswordDialog->showError(QString::fromUtf8(msg.errorMessage.c_str()));

				return;
			}

			m_changePasswordDialog->clearFields();
			m_changePasswordDialog->accept();
			QMessageBox::information(this, tr("Password Changed"), tr("Your password has been updated."));
		});

	const QDir appDir(QCoreApplication::applicationDirPath());
	m_settingsFilePath = appDir.filePath("GamesClient.ini");
	m_caCertFilePath = appDir.filePath("config/ca.crt");
	m_settingsDialog->loadSettings(m_settingsFilePath);
	applyTheme(m_settingsDialog->getTheme());
	updateAccountActions();

	if (m_settingsDialog->getConnectOnStart())
		openLoginDialog();
}

void MainWindow::submitAuthRequest(const Games::AuthRequestMsg& req)
{
	if (m_networkClient->isConnected())
	{
		m_networkClient->sendAuthRequest(req);

		return;
	}

	m_pendingAuthRequest = req;
	m_ui->placeholderLabel->setText(tr("Connecting to %1:%2...")
		.arg(m_settingsDialog->getHost())
		.arg(m_settingsDialog->getPort()));

	if (!m_networkClient->connectToServer(
		m_settingsDialog->getHost(),
		static_cast<uint16_t>(m_settingsDialog->getPort()),
		m_caCertFilePath))
	{
		m_pendingAuthRequest.reset();
	}
	updateAccountActions();
}

void MainWindow::openLoginDialog()
{
	QSettings settings(m_settingsFilePath, QSettings::IniFormat);
	const bool remember = settings.value("account/rememberUsername", true).toBool();
	const QString rememberedUser = settings.value("account/username", QString()).toString();

	m_loginDialog->clearPasswords();
	m_loginDialog->showError(QString());
	m_loginDialog->setBusy(false);
	m_loginDialog->setRememberedUsername(rememberedUser, remember);
	m_loginDialog->open();
}

void MainWindow::updateAccountActions()
{
	const bool connected = m_networkClient->isConnected();
	const bool loggedIn = connected && !m_loggedInUser.isEmpty();

	m_actionConnect->setEnabled(!connected);
	m_actionDisconnect->setEnabled(connected);
	m_actionChangePassword->setEnabled(loggedIn);
}

void MainWindow::saveRememberedUsername(const QString& username, bool remember)
{
	QSettings settings(m_settingsFilePath, QSettings::IniFormat);
	settings.setValue("account/rememberUsername", remember);
	settings.setValue("account/username", remember ? username : QString());
}
