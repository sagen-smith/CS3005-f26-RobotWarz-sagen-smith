CXX = g++
CXXFLAGS = -std=c++20 -Wall -Wextra -pedantic

all: RobotWarz test_robot

RobotWarz: main.o Arena.o RobotBase.o
	$(CXX) $(CXXFLAGS) main.o Arena.o RobotBase.o -ldl -o RobotWarz

main.o: main.cpp Arena.h RobotBase.h RadarObj.h
	$(CXX) $(CXXFLAGS) -c main.cpp

Arena.o: Arena.cpp Arena.h RobotBase.h RadarObj.h
	$(CXX) $(CXXFLAGS) -c Arena.cpp

RobotBase.o: RobotBase.cpp RobotBase.h RadarObj.h
	$(CXX) $(CXXFLAGS) -fPIC -c RobotBase.cpp

test_robot: test_robot.cpp RobotBase.o
	$(CXX) $(CXXFLAGS) test_robot.cpp RobotBase.o -ldl -o test_robot

clean:
	rm -f *.o RobotWarz test_robot *.so robots/*.so
