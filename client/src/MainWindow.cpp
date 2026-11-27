#include "MainWindow.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QMessageBox>

#include "Theme.hpp"

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent), m_ui(std::make_unique<Ui::MainWindow>())
{
	m_ui->setupUi(this);

	QMenu* fileMenu = m_ui->menubar->addMenu(tr("&File"));
	fileMenu->addAction(m_ui->actionSettings);
	fileMenu->addSeparator();
	fileMenu->addAction(m_ui->actionQuit);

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
	m_networkClient = std::make_unique<NetworkClient>(this);

	connect(m_networkClient.get(), &NetworkClient::connected, this, [this]()
	{
		m_ui->placeholderLabel->setText(tr("Connected to %1:%2")
			.arg(m_settingsDialog->getHost())
			.arg(m_settingsDialog->getPort()));
	});
	connect(m_networkClient.get(), &NetworkClient::disconnected, this, [this]()
	{
		m_ui->placeholderLabel->setText(tr("Disconnected from server."));
	});
	connect(m_networkClient.get(), &NetworkClient::connectionFailed, this, [this]()
	{
		m_ui->placeholderLabel->setText(tr("Unable to connect to %1:%2.")
			.arg(m_settingsDialog->getHost())
			.arg(m_settingsDialog->getPort()));
	});
	connect(m_networkClient.get(), &NetworkClient::errorOccurred, this, [this](const QString& err)
	{
		m_ui->placeholderLabel->setText(tr("Connection error: %1").arg(err));
	});

	const QDir appDir(QCoreApplication::applicationDirPath());
	m_settingsFilePath = appDir.filePath("GamesClient.ini");
	m_caCertFilePath = appDir.filePath("config/ca.crt");
	m_settingsDialog->loadSettings(m_settingsFilePath);
	applyTheme(m_settingsDialog->getTheme());

	if (m_settingsDialog->getConnectOnStart())
		connectUsingSettings();
}

void MainWindow::connectUsingSettings()
{
	m_ui->placeholderLabel->setText(tr("Connecting to %1:%2...")
		.arg(m_settingsDialog->getHost())
		.arg(m_settingsDialog->getPort()));
	m_networkClient->connectToServer(
		m_settingsDialog->getHost(),
		static_cast<uint16_t>(m_settingsDialog->getPort()),
		m_caCertFilePath);
}
