#include "Arena.h"
#include <iostream>

int main(int argc, char* argv[])
{
	if (argc != 2)
	{
		std::cerr << "Usage: ./RobotWarz config.txt\n";
		return 1;
	}

	Arena arena;

	if (!arena.loadConfig(argv[1]))
	{
		return 1;
	}

	arena.setupBoard();

	if (!arena.loadRobots())
	{
		return 1;
	}

	arena.run();

	return 0;
}
