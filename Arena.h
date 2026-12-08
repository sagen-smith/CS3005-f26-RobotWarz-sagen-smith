#pragma once

#include <string>
#include <vector>
#include "RobotBase.h"

class Arena
{
private:
	int m_height;
	int m_width;
	int m_max_rounds;
	double m_sleep_interval;
	bool m_live;

	int m_flamethrowers;
	int m_pits;
	int m_mounds;

	std::vector<std::vector<char>> m_board;
	std::vector<RobotBase*> m_robots;
	std::vector<void*> m_handles;

public:
	Arena();
	~Arena();

	bool loadConfig(const std::string& filename);
	bool inBounds(int row, int col) const;

	void setupBoard();
	void placeObstacles(char type, int count);
	void printBoard() const;

	bool loadRobots();
	bool placeRobot(RobotBase* robot);
	RobotBase* robotAt(int row, int col) const;
	char cellType(int row, int col) const;

	std::vector<RadarObj> scanRadar(
		RobotBase* robot, int direction) const;

	void run();
	void moveRobot(RobotBase* robot, int direction, int distance);
	void damageRobot(RobotBase* robot, int minimum, int maximum);
	void shootRobot(RobotBase* robot, int row, int col);
	void hitCell(RobotBase* shooter, int row, int col, int minimum, int maximum);
};
