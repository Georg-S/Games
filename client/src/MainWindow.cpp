#include "MainWindow.hpp"

#include <QApplication>

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent), m_ui(std::make_unique<Ui::MainWindow>())
{
	m_ui->setupUi(this);

	QMenu* fileMenu = m_ui->menubar->addMenu(tr("&File"));
	fileMenu->addAction(m_ui->actionSettings);
	fileMenu->addSeparator();
	fileMenu->addAction(m_ui->actionQuit);

	QMenu* helpMenu = m_ui->menubar->addMenu(tr("&Help"));
	helpMenu->addAction(m_ui->actionAbout);

	connect(m_ui->actionSettings, &QAction::triggered, this, &MainWindow::on_actionSettings_triggered);
	connect(m_ui->actionQuit, &QAction::triggered, this, &MainWindow::on_actionQuit_triggered);
	connect(m_ui->actionAbout, &QAction::triggered, this, &MainWindow::on_actionAbout_triggered);

	m_settingsDialog = std::make_unique<SettingsDialog>(this);
}

void MainWindow::on_actionSettings_triggered()
{
	m_settingsDialog->show();
}

void MainWindow::on_actionQuit_triggered()
{
	QApplication::quit();
}

void MainWindow::on_actionAbout_triggered()
{
	QMessageBox::about(this, tr("About Games"), tr("Games client"));
}
