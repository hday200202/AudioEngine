debug:
	@mkdir -p bin
	@clear
	@echo "building debug..."
	g++ -Isrc -Isrc/Audio -Iext -std=c++26 -O0 -g -o bin/main src/main.cpp

release:
	@mkdir -p bin
	@clear
	@echo "building release..."
	g++ -Isrc -Isrc/Audio -Iext -std=c++26 -O3 -o bin/main src/main.cpp