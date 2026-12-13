#pragma once

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <memory>
#include <vector>

#include "player.h"
#include "camera.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

//must match CHUNK_LENGTH in vertex_shader.glsl !!!!!!
const unsigned short int CHUNK_LENGTH = 32, CHUNK_VERTEX_LENGTH = CHUNK_LENGTH + 1;
const float CHUNK_LENGTH_RECIPROCAL = 1.0f / CHUNK_LENGTH;

//no data cells not drawn
const float NO_DATA = -1.0e30f;

class world {
private:
	//WORLD SETTINGS
	const unsigned short int RENDER_DISTANCE_CHUNKS = 50;
	//heightmap size in vertices (cells = vertices - 1)
	//loaded terrain is cropped or padded with NO_DATA
	static const int MAP_WIDTH = 2049, MAP_LENGTH = 2049;
	//map scale
	const float METRES_PER_CELL = 20.0f;

	//TERRAIN DATA SETTINGS
	const char* TERRAIN_DATA_PATH = "terrain_data/data/liwu";

	//SAMPLE TERRAIN SETTINGS
	const float MOUNTAIN_HEIGHT = 200.0f, MOUNTAIN_RADIUS = 500.0f;

	//player data
	int playerChunkX = 0, playerChunkY = 0, lastPlayerChunkX = 1, lastPlayerChunkY = 1;
	glm::vec3 playerPosition{};

	player& playerOne;
	camera& cam;

	//world data
	struct chunk {
		int chunkX{}, chunkY{};
		unsigned int VAO{}, SSBO{};
		unsigned int vertexCount = 0;
		bool needsUpdate = true, notInFOV = false;
	};

	//heightMap[x + MAP_WIDTH * y], x = east, y = south (row 0 = north edge)
	std::vector<float> heightMap;

	struct pairHash {
		std::size_t operator()(const std::pair<int, int>& pair) const {
			//funkcja oblicza hash dla unordered_map aby adresowac chunki
			std::size_t h1 = std::hash<int>{}(pair.first);
			std::size_t h2 = std::hash<int>{}(pair.second);
			return h1 ^ (h2 << 1); //przesuniecie bitu i kombinacja haszy
		}
	};

	std::unordered_map<std::pair<int, int>, std::unique_ptr<chunk>, pairHash> chunks;
	std::unordered_set<std::pair<int, int>, pairHash> existingChunks;

	void generateChunkMesh(chunk& c);
	void fillChunkHeights(const chunk& c, std::vector<float>& vertices) const;
	void generateSampleTerrain();

	void newChunk(int x, int y);
	void deleteChunk(int x, int y);

	//NO_DATA outside the map
	float getHeight(int x, int y) const;

	inline int get2dCoordChunk(int x, int y) const {
		return x + CHUNK_VERTEX_LENGTH * y;
	}
	inline int get2dCoordMap(int x, int y) const {
		return x + MAP_WIDTH * y;
	}

public:
	world(player& playerOne, camera& cam);

	//alias chunk type
	using Chunk = chunk;

	void updatePlayerPosition();
	void createChunks();
	void updateTerrain(const std::vector<double>& heights, int nx, int ny);

	const std::unordered_map<std::pair<int, int>, std::unique_ptr<Chunk>, pairHash>& getChunks() const {
		return chunks;
	}
};
