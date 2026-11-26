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
	const QDir appDir(QCoreApplication::applicationDirPath());
	m_settingsFilePath = appDir.filePath("GamesClient.ini");
	m_caCertFilePath = appDir.filePath("config/ca.crt");
	m_settingsDialog->loadSettings(m_settingsFilePath);
	applyTheme(m_settingsDialog->getTheme());
}
