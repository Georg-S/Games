#pragma once
#include <QMainWindow>

#include "ui_mainwindow.h"

class MainWindow : public QMainWindow
{
	Q_OBJECT
public:
	explicit MainWindow(QWidget* parent = nullptr);

private:
	std::unique_ptr<Ui::MainWindow> m_ui;
};
