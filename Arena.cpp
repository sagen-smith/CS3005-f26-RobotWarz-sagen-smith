#include "Arena.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <dlfcn.h>
#include <set>
#include <algorithm>
#include <cmath>
#include <thread>
#include <chrono>

Arena::Arena()
	: m_height(20), m_width(20),
	m_max_rounds(10000), m_sleep_interval(0.5),
	m_live(true), m_flamethrowers(5),
	m_pits(5), m_mounds(5)
{
	std::srand(std::time(nullptr));
}

bool Arena::loadConfig(const std::string& filename)
{
	std::ifstream file(filename);

	if (!file)
	{
		std::cerr << "Unable to open configuration file.\n";
		return false;
	}

	std::string line;

	while (std::getline(file, line))
	{
		std::stringstream ss(line);
		std::string key;

		std::getline(ss, key, ':');

		if (key == "Arena_Size")
		{
			ss >> m_height >> m_width;
		}
		else if (key == "Max_Rounds")
		{
			ss >> m_max_rounds;
		}
		else if (key == "Sleep_interval")
		{
			ss >> m_sleep_interval;
		}
		else if (key == "Game_State_Live")
		{
			ss >> std::boolalpha >> m_live;
		}
		else if (key == "Flamethrowers")
		{
			ss >> m_flamethrowers;
		}
		else if (key == "Pits")
		{
			ss >> m_pits;
		}
		else if (key == "Mounds")
		{
			ss >> m_mounds;
		}

		if (ss.fail())
		{
			std::cerr << "Invalid configuration: " << line << "\n";
			return false;
		}
	}

	if (m_height <= 0 || m_width <= 0 ||
		m_max_rounds <= 0 || m_sleep_interval < 0 ||
		m_flamethrowers < 0 || m_pits < 0 ||
		m_mounds < 0)
	{
		std::cerr << "Invalid configuration values.\n";
		return false;
	}

	if (m_flamethrowers + m_pits + m_mounds >=
		m_height * m_width)
	{
		std::cerr << "Too many obstacles.\n";
		return false;
	}

	return true;
}

bool Arena::inBounds(int row, int col) const
{
	return row >= 0 && row < m_height &&
		col >= 0 && col < m_width;
}

void Arena::setupBoard()
{
	m_board.assign(m_height,
		std::vector<char>(m_width, '.'));

	placeObstacles('F', m_flamethrowers);
	placeObstacles('P', m_pits);
	placeObstacles('M', m_mounds);
}

void Arena::placeObstacles(char type, int count)
{
	int placed = 0;

	while (placed < count)
	{
		int row = std::rand() % m_height;
		int col = std::rand() % m_width;

		if (m_board[row][col] == '.')
		{
			m_board[row][col] = type;
			placed++;
		}
	}
}

void Arena::printBoard() const
{
	std::cout << "    ";

	for (int col = 0; col < m_width; col++)
	{
		std::cout << std::setw(3) << col;
	}

	std::cout << "\n";

	for (int row = 0; row < m_height; row++)
	{
		std::cout << std::setw(3) << row << " ";

		for (int col = 0; col < m_width; col++)
		{
			RobotBase* robot = robotAt(row, col);

			if (robot)
			{
				std::string symbol;
				symbol += cellType(row, col);
				symbol += robot->m_character;

				std::cout << std::setw(3) << symbol;
			}
			else
			{
				std::cout << std::setw(3)
					<< m_board[row][col];
			}
		}

		std::cout << "\n";
	}
}

Arena::~Arena()
{
	for (RobotBase* robot : m_robots)
	{
		delete robot;
	}

	for (void* handle : m_handles)
	{
		dlclose(handle);
	}
}

bool Arena::loadRobots()
{
	if (!std::filesystem::is_directory("."))
	{
		std::cerr << "Robots directory not found.\n";
		return false;
	}

	for (const auto& entry :
		std::filesystem::directory_iterator("."))
	{
		if (!entry.is_regular_file())
		{
			continue;
		}

		std::string filename = entry.path().string();
		std::string name = entry.path().filename().string();

		if (name.rfind("Robot_", 0) != 0 ||
			entry.path().extension() != ".cpp")
		{
			continue;
		}

		std::string shared_lib = filename;
		shared_lib.replace(shared_lib.size() - 4, 4, ".so");

		std::string command =
			"g++ -shared -fPIC -o \"" + shared_lib +
			"\" \"" + filename +
			"\" RobotBase.o -I. -std=c++20";

		std::cout << "Compiling " << filename << "\n";

		if (std::system(command.c_str()) != 0)
		{
			std::cerr << "Compilation failed.\n";
			continue;
		}

		void* handle = dlopen(shared_lib.c_str(), RTLD_LAZY);

		if (!handle)
		{
			std::cerr << dlerror() << "\n";
			continue;
		}

		RobotFactory create_robot =
			reinterpret_cast<RobotFactory>(
				dlsym(handle, "create_robot"));

		if (!create_robot)
		{
			std::cerr << "Robot factory not found.\n";
			dlclose(handle);
			continue;
		}

		RobotBase* robot = create_robot();

		if (!robot || !placeRobot(robot))
		{
			delete robot;
			dlclose(handle);
			continue;
		}
		if (robot->m_name == "Blank_Robot")
		{
			robot->m_name = entry.path().stem().string();
		}

		m_robots.push_back(robot);
		m_handles.push_back(handle);

		std::cout << "Loaded " << robot->m_name << "\n";
	}

	if (m_robots.size() < 2)
	{
		std::cerr << "At least two robots are required.\n";
		return false;
	}

	return true;
}

RobotBase* Arena::robotAt(int row, int col) const
{
	for (RobotBase* robot : m_robots)
	{
		int r, c;
		robot->get_current_location(r, c);

		if (r == row && c == col)
		{
			return robot;
		}
	}

	return nullptr;
}

char Arena::cellType(int row, int col) const
{
	RobotBase* robot = robotAt(row, col);

	if (robot)
	{
		if (robot->get_health() > 0)
		{
			return 'R';
		}

		return 'X';
	}

	return m_board[row][col];
}

bool Arena::placeRobot(RobotBase* robot)
{
	std::vector<std::pair<int, int>> empty;

	for (int row = 0; row < m_height; row++)
	{
		for (int col = 0; col < m_width; col++)
		{
			if (cellType(row, col) == '.')
			{
				empty.push_back({row, col});
			}
		}
	}

	std::string symbols = "@#$%&!?ABCDEFGHIJKLMNOPQRSTUVWXYZ";

	if (empty.empty() || m_robots.size() >= symbols.size())
	{
		return false;
	}

	auto location = empty[std::rand() % empty.size()];

	robot->set_boundaries(m_height - 1, m_width - 1);
	robot->m_character = symbols[m_robots.size()];
	robot->move_to(location.first, location.second);

	return true;
}

std::vector<RadarObj> Arena::scanRadar(
	RobotBase* robot, int direction) const
{
	std::vector<RadarObj> results;
	std::set<std::pair<int, int>> visited;

	int row, col;
	robot->get_current_location(row, col);

	auto scanCell = [&](int r, int c)
	{
		if (!inBounds(r, c))
		{
			return;
		}

		if (r == row && c == col)
		{
			return;
		}

		if (!visited.insert({r, c}).second)
		{
			return;
		}

		char type = cellType(r, c);

		if (type != '.')
		{
			results.emplace_back(type, r, c);
		}
	};

	if (direction < 0 || direction > 8)
	{
		return results;
	}

	if (direction == 0)
	{
		for (int i = 1; i <= 8; i++)
		{
			scanCell(row + directions[i].first,
				col + directions[i].second);
		}

		return results;
	}

	int dr = directions[direction].first;
	int dc = directions[direction].second;

	int r = row + dr;
	int c = col + dc;

	while (inBounds(r, c))
	{
		scanCell(r, c);
		scanCell(r - dc, c + dr);
		scanCell(r + dc, c - dr);

		r += dr;
		c += dc;
	}

	return results;
}

void Arena::run()
{
	int round = 1;

	while (round <= m_max_rounds)
	{
		for (RobotBase* robot : m_robots)
		{
			int alive = 0;

			for (RobotBase* current : m_robots)
			{
				if (current->get_health() > 0)
				{
					alive++;
				}
			}

			if (alive <= 1 || round > m_max_rounds)
			{
				break;
			}

			if (robot->get_health() <= 0)
			{
				continue;
			}

			if (m_live)
			{
				std::cout << "\n===== Round "
					<< round << " =====\n";

				printBoard();

				std::cout << robot->print_stats() << "\n";
			}

			int radar_direction = 0;
			robot->get_radar_direction(radar_direction);

			std::vector<RadarObj> results =
				scanRadar(robot, radar_direction);

			robot->process_radar_results(results);

			if (m_live)
			{
				std::cout << "Radar direction: "
					<< radar_direction << "\n";

				for (const RadarObj& obj : results)
				{
					std::cout << obj.m_type << " at ("
						<< obj.m_row << ","
						<< obj.m_col << ")\n";
				}
			}

			int shot_row = 0;
			int shot_col = 0;

			if (robot->get_shot_location(shot_row, shot_col))
			{
				shootRobot(robot, shot_row, shot_col);
			}
			else
			{
				int direction = 0;
				int distance = 0;

				robot->get_move_direction(direction, distance);

				moveRobot(robot, direction, distance);
			}

			if (m_live)
			{
				std::cout << std::flush;

				std::this_thread::sleep_for(
					std::chrono::duration<double>(
						m_sleep_interval));
			}

			round++;
		}

		int alive = 0;

		for (RobotBase* robot : m_robots)
		{
			if (robot->get_health() > 0)
			{
				alive++;
			}
		}

		if (alive <= 1)
		{
			break;
		}
	}

	std::cout << "\n===== GAME OVER =====\n";
	std::cout << "Rounds completed: " << round - 1 << "\n\n";

	printBoard();

	int alive = 0;
	RobotBase* winner = nullptr;

	for (RobotBase* robot : m_robots)
	{
		std::cout << robot->print_stats();

		if (robot->get_health() > 0)
		{
			alive++;
			winner = robot;
			std::cout << " ALIVE";
		}
		else
		{
			std::cout << " DESTROYED";
		}

		std::cout << "\n";
	}

	if (alive == 1)
	{
		std::cout << "\nWinner: "
			<< winner->m_name << "\n";
	}
	else if (alive == 0)
	{
		std::cout << "\nDraw: All robots destroyed.\n";
	}
	else
	{
		std::cout << "\nDraw: Maximum rounds reached.\n";
	}
}

void Arena::damageRobot(RobotBase* robot, int minimum, int maximum)
{
	if (robot->get_health() <= 0)
	{
		return;
	}

	int damage = minimum + std::rand() % (maximum - minimum + 1);

	damage = damage * (100 - robot->get_armor() * 10) / 100;

	robot->take_damage(damage);
	robot->reduce_armor(1);

	if (m_live)
	{
		std::cout << robot->m_name << " takes "
			<< damage << " damage.\n";
	}

	if (robot->get_health() == 0)
	{
		int row, col;
		robot->get_current_location(row, col);

		if (m_board[row][col] == 'F')
		{
			m_board[row][col] = '.';
		}

		if (m_live)
		{
			std::cout << robot->m_name
				<< " has been destroyed.\n";
		}
	}
}

void Arena::moveRobot(RobotBase* robot, int direction, int distance)
{
	if (direction < 1 || direction > 8 || distance <= 0)
	{
		return;
	}

	distance = std::min(distance, robot->get_move_speed());

	int row, col;
	robot->get_current_location(row, col);

	for (int step = 0; step < distance; step++)
	{
		int next_row = row + directions[direction].first;
		int next_col = col + directions[direction].second;

		if (!inBounds(next_row, next_col))
		{
			break;
		}

		char cell = cellType(next_row, next_col);

		if (cell == 'M' || cell == 'R' || cell == 'X')
		{
			break;
		}

		robot->move_to(next_row, next_col);

		row = next_row;
		col = next_col;

		if (cell == 'P')
		{
			robot->disable_movement();

			if (m_live)
			{
				std::cout << robot->m_name
					<< " fell into a pit.\n";
			}

			break;
		}

		if (cell == 'F')
		{
			damageRobot(robot, 30, 50);

			if (robot->get_health() == 0)
			{
				break;
			}
		}
	}

	if (m_live)
	{
		std::cout << robot->m_name << " is at ("
			<< row << "," << col << ")\n";
	}
}

void Arena::hitCell(RobotBase* shooter, int row, int col,
	int minimum, int maximum)
{
	if (!inBounds(row, col))
	{
		return;
	}

	RobotBase* target = robotAt(row, col);

	if (target && target != shooter &&
		target->get_health() > 0)
	{
		damageRobot(target, minimum, maximum);
	}
}

void Arena::shootRobot(RobotBase* robot, int row, int col)
{
	if (!inBounds(row, col))
	{
		return;
	}

	int start_row, start_col;
	robot->get_current_location(start_row, start_col);

	int dr = row - start_row;
	int dc = col - start_col;

	int distance = std::max(std::abs(dr), std::abs(dc));

	WeaponType weapon = robot->get_weapon();

	if (m_live)
	{
		std::cout << robot->m_name << " fires at ("
			<< row << "," << col << ")\n";
	}

	if (weapon == grenade)
	{
		if (robot->get_grenades() <= 5)
		{
			return;
		}

		robot->decrement_grenades();

		for (int r = row - 1; r <= row + 1; r++)
		{
			for (int c = col - 1; c <= col + 1; c++)
			{
				hitCell(robot, r, c, 10, 40);
			}
		}

		return;
	}

	if (distance == 0)
	{
		return;
	}

	if (weapon == hammer)
	{
		if (distance == 1)
		{
			hitCell(robot, row, col, 50, 60);
		}

		return;
	}

	double row_step = static_cast<double>(dr) / distance;
	double col_step = static_cast<double>(dc) / distance;

	if (weapon == railgun)
	{
		for (int step = 1; ; step++)
		{
			int r = start_row + static_cast<int>(std::round(row_step * step));
			int c = start_col + static_cast<int>(std::round(col_step * step));

			if (!inBounds(r, c))
			{
				break;
			}

			hitCell(robot, r, c, 10, 20);
		}
	}
	else if (weapon == flamethrower)
	{
		std::set<std::pair<int, int>> affected;

		for (int step = 1; step <= 4; step++)
		{
			int r = std::lround(start_row + row_step * step);
			int c = std::lround(start_col + col_step * step);

			for (int offset = -1; offset <= 1; offset++)
			{
				int rr = r;
				int cc = c;

				if (std::abs(dr) >= std::abs(dc))
				{
					cc += offset;
				}
				else
				{
					rr += offset;
				}

				if (inBounds(rr, cc))
				{
					affected.insert({rr, cc});
				}
			}
		}

		for (const auto& cell : affected)
		{
			hitCell(robot, cell.first, cell.second, 30, 50);
		}
	}
}
