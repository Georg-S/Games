#include "MainWindow.hpp"

#include <QApplication>
#include <QIcon>
#include <QStringList>

int main(int argc, char* argv[])
{
	QApplication app(argc, argv);
	app.setWindowIcon(QIcon(":/icons/app-icon.svg"));

	const QStringList args = app.arguments();
	QString autoUser;
	QString autoPass;
	bool hasAutoLogin = false;
	int posX = -1;
	int posY = -1;

	for (int i = 1; i < args.size(); ++i)
	{
		if (args[i] == "--auto-login" && i + 2 < args.size())
		{
			autoUser = args[i + 1];
			autoPass = args[i + 2];
			hasAutoLogin = true;
			i += 2;
		}
		else if (args[i] == "--pos" && i + 1 < args.size())
		{
			const QStringList parts = args[i + 1].split(',');
			if (parts.size() == 2)
			{
				posX = parts[0].toInt();
				posY = parts[1].toInt();
			}
			++i;
		}
	}

	MainWindow mainWindow(!hasAutoLogin);
	if (posX >= 0 && posY >= 0)
		mainWindow.move(posX, posY);
	mainWindow.show();

	if (hasAutoLogin)
		mainWindow.autoSignIn(autoUser, autoPass, true);

	return app.exec();
}
