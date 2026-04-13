all: client shm_init deinit

client: client.o
	g++ -std=c++17 -pthread client.o -o client

shm_init: shm_init.o
	g++ -std=c++17 -pthread shm_init.o -o shm_init

deinit: deinit.o
	g++ -std=c++17 -pthread deinit.o -o deinit


client.o: client.cpp
	g++ -std=c++17 -c client.cpp -o client.o

shm_init.o: shm_init.cpp
	g++ -std=c++17 -c shm_init.cpp -o shm_init.o

deinit.o: deinit.cpp
	g++ -std=c++17 -c deinit.cpp -o deinit.o


release:
	g++ -std=c++17 -O2 -DNDEBUG -pthread client.cpp -o client
	g++ -std=c++17 -O2 -DNDEBUG -pthread shm_init.cpp -o shm_init
	g++ -std=c++17 -O2 -DNDEBUG -pthread deinit.cpp -o deinit


debug:
	g++ -std=c++17 -g -O0 -pthread client.cpp -o client
	g++ -std=c++17 -g -O0 -pthread shm_init.cpp -o shm_init
	g++ -std=c++17 -g -O0 -pthread deinit.cpp -o deinit


test: debug
	./shm_init 2
	printf "get balance 0\nexit\n" | ./client
	printf "add_all 100\nget balance 0\nexit\n" | ./client
	printf "transfer 0 1 50\nget balance 0\nget balance 1\nexit\n" | ./client
	./deinit


memcheck: debug
	./shm_init 2
	printf "add_all 100\nexit\n" | valgrind --leak-check=full ./client
	./deinit


helgrind: debug
	./shm_init 2
	printf "add_all 100\nexit\n" | valgrind --tool=helgrind ./client
	./deinit


coverage:
	g++ -std=c++17 -g -O0 --coverage -pthread client.cpp -o client
	g++ -std=c++17 -g -O0 --coverage -pthread shm_init.cpp -o shm_init
	g++ -std=c++17 -g -O0 --coverage -pthread deinit.cpp -o deinit

	./shm_init 2
	printf "add_all 100\nexit\n" | ./client
	printf "transfer 0 1 50\nexit\n" | ./client
	./deinit

	gcov client.cpp shm_init.cpp deinit.cpp


clean:
	rm -f *.o client shm_init deinit *.gcno *.gcda *.gcov
