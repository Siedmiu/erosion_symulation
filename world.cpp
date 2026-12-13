#include "world.h"
#include <iostream>
#include <chrono>
#include <cmath>
#include <algorithm>
#include "terrain_loader.h"
#include "asset_path.h"

world::world(player& playerOne, camera& cam) : playerOne(playerOne), cam(cam) {
	if (!loadTerrain(assetPath(TERRAIN_DATA_PATH), heightMap, MAP_WIDTH, MAP_LENGTH, METRES_PER_CELL, NO_DATA)) {
		std::cerr << "Terrain data not found!" << std::endl;
		generateSampleTerrain();
	}
}

void world::updatePlayerPosition() {
	playerPosition = playerOne.getPlayerPosition();
	playerChunkX = int(playerPosition.x * CHUNK_LENGTH_RECIPROCAL);
	playerChunkY = int(playerPosition.y * CHUNK_LENGTH_RECIPROCAL);
}

void world::createChunks() {
	if (playerChunkX == lastPlayerChunkX && playerChunkY == lastPlayerChunkY) return;
	lastPlayerChunkX = playerChunkX;
	lastPlayerChunkY = playerChunkY;

	std::unordered_set<std::pair<int, int>, pairHash> requiredChunks;
	//tolerance chunks to reduce loading when player moves across chunk borders repetably
	std::unordered_set<std::pair<int, int>, pairHash> toleranceChunks;

	//determine the circle of chunks
	for (int dx = 0; dx <= RENDER_DISTANCE_CHUNKS; ++dx) {
		for (int dy = 0; dy <= RENDER_DISTANCE_CHUNKS; ++dy) {
			if (dx * dx + dy * dy <= RENDER_DISTANCE_CHUNKS * RENDER_DISTANCE_CHUNKS) {

				if (dx != 0 || dy != 0) {
					requiredChunks.emplace(playerChunkX + dx, playerChunkY + dy);
					requiredChunks.emplace(playerChunkX - dx, playerChunkY + dy);
					requiredChunks.emplace(playerChunkX + dx, playerChunkY - dy);
					requiredChunks.emplace(playerChunkX - dx, playerChunkY - dy);

					toleranceChunks.emplace(playerChunkX + dx, playerChunkY + dy);
					toleranceChunks.emplace(playerChunkX - dx, playerChunkY + dy);
					toleranceChunks.emplace(playerChunkX + dx, playerChunkY - dy);
					toleranceChunks.emplace(playerChunkX - dx, playerChunkY - dy);
				} else if (dx != 0 || dy == 0) {
					requiredChunks.emplace(playerChunkX + dx, playerChunkY);
					requiredChunks.emplace(playerChunkX - dx, playerChunkY);

					toleranceChunks.emplace(playerChunkX + dx, playerChunkY);
					toleranceChunks.emplace(playerChunkX - dx, playerChunkY);
				} else if (dx == 0 || dy != 0) {
					requiredChunks.emplace(playerChunkX, playerChunkY + dy);
					requiredChunks.emplace(playerChunkX, playerChunkY - dy);

					toleranceChunks.emplace(playerChunkX, playerChunkY + dy);
					toleranceChunks.emplace(playerChunkX, playerChunkY - dy);
				} else if (dx == 0 || dy == 0) {
					requiredChunks.emplace(playerChunkX, playerChunkY);

					toleranceChunks.emplace(playerChunkX, playerChunkY);
				}

			} else if (dx * dx + dy * dy <= (RENDER_DISTANCE_CHUNKS + 1) * (RENDER_DISTANCE_CHUNKS + 1)) {
				toleranceChunks.emplace(playerChunkX + dx, playerChunkY + dy);
				toleranceChunks.emplace(playerChunkX - dx, playerChunkY + dy);
				toleranceChunks.emplace(playerChunkX + dx, playerChunkY - dy);
				toleranceChunks.emplace(playerChunkX - dx, playerChunkY - dy);
			}	
		}
	}


	/*std::vector<std::thread> threads;
	for (const auto& chunk : requiredChunks) {
		if (existingChunks.find(chunk) == existingChunks.end()) {
			threads.emplace_back(&world::newChunk, this, chunk.first, chunk.second);
		}
	}
	for (auto& thread : threads) {
		if (thread.joinable()) {
			thread.join();
		}
	}*/
	
	
	for (const auto& chunk : requiredChunks) {
		if (existingChunks.find(chunk) == existingChunks.end()) {
			newChunk(chunk.first, chunk.second);
		}
	}


	auto tempExistingChunks = existingChunks;

	existingChunks = std::move(requiredChunks);

	for (auto it = tempExistingChunks.begin(); it != tempExistingChunks.end();) {
		if (toleranceChunks.find(*it) == toleranceChunks.end()) {
			deleteChunk(it->first, it->second);
			it = tempExistingChunks.erase(it);
		}
		else {
			++it;
		}
	}

	for (const auto& chunk : tempExistingChunks) {
		if (toleranceChunks.find(chunk) != toleranceChunks.end() &&
			existingChunks.find(chunk) == existingChunks.end()) {
			existingChunks.emplace(chunk);
		}
	}
}

void world::generateChunkMesh(chunk& c) {
	//chunk mesh from heights
	//the last row and column are shared with the neighbouring chunks
	//vertex shader: cell -> point
	// geometry shader cell -> 2 triangles
	std::vector<float> vertices(CHUNK_VERTEX_LENGTH * CHUNK_VERTEX_LENGTH);
	fillChunkHeights(c, vertices);

	//VAO for a draw command
	glCreateVertexArrays(1, &c.VAO);
	glBindVertexArray(c.VAO);

	//SSBO holds vertex heights
	//dynamic, can update with glNamedBufferSubData
	glCreateBuffers(1, &c.SSBO);
	glNamedBufferStorage(c.SSBO, vertices.size() * sizeof(float), vertices.data(), GL_DYNAMIC_STORAGE_BIT);

	//bind point
	glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, c.SSBO);

	//one point per cell
	c.vertexCount = CHUNK_LENGTH * CHUNK_LENGTH;
	c.needsUpdate = false;
	c.notInFOV = false;
}

void world::fillChunkHeights(const chunk& c, std::vector<float>& vertices) const {
	const int originX = c.chunkX * CHUNK_LENGTH;
	const int originY = c.chunkY * CHUNK_LENGTH;
	for (int cy = 0; cy < CHUNK_VERTEX_LENGTH; cy++) {
		for (int cx = 0; cx < CHUNK_VERTEX_LENGTH; cx++) {
			vertices[get2dCoordChunk(cx, cy)] = getHeight(originX + cx, originY + cy);
		}
	}
}

void world::updateTerrain(const std::vector<double>& heights, int nx, int ny) {
	const float heightScale = 1.0f / METRES_PER_CELL;
	for (int y = 0; y < std::min(ny, MAP_LENGTH); y++) {
		for (int x = 0; x < std::min(nx, MAP_WIDTH); x++) {
			float& cell = heightMap[get2dCoordMap(x, y)];
			if (cell != NO_DATA) cell = float(heights[x + size_t(nx) * y]) * heightScale;
		}
	}

	std::vector<float> vertices(CHUNK_VERTEX_LENGTH * CHUNK_VERTEX_LENGTH);
	for (const auto& chunkPair : chunks) {
		const chunk& c = *chunkPair.second;
		if (c.chunkX * CHUNK_LENGTH >= nx || c.chunkY * CHUNK_LENGTH >= ny) continue;
		fillChunkHeights(c, vertices);
		glNamedBufferSubData(c.SSBO, 0, vertices.size() * sizeof(float), vertices.data());
	}
}

void world::generateSampleTerrain() {
	//test terrain
	heightMap.resize(size_t(MAP_WIDTH) * MAP_LENGTH);

	const float centerX = (MAP_WIDTH - 1) * 0.5f;
	const float centerY = (MAP_LENGTH - 1) * 0.5f;
	const float radiusSquaredReciprocal = 1.0f / (MOUNTAIN_RADIUS * MOUNTAIN_RADIUS);

	for (int y = 0; y < MAP_LENGTH; y++) {
		for (int x = 0; x < MAP_WIDTH; x++) {
			float dx = x - centerX;
			float dy = y - centerY;
			heightMap[get2dCoordMap(x, y)] = MOUNTAIN_HEIGHT * std::exp(-(dx * dx + dy * dy) * radiusSquaredReciprocal);
		}
	}
}

void world::newChunk(int x, int y) {
	//skip for chunks with no cells
	if (x < 0 || y < 0 || x * CHUNK_LENGTH >= MAP_WIDTH - 1 || y * CHUNK_LENGTH >= MAP_LENGTH - 1) return;

	//auto zamiast std::unordered_map<std::pair<int, int>, chunk, pairHash> chunks;
	//unique ptr heap;
	auto newChunk = std::make_unique<chunk>();
	newChunk->chunkX = x;
	newChunk->chunkY = y;
	newChunk->needsUpdate = true;
	newChunk->VAO = 0;
	newChunk->SSBO = 0;

	//chunk mesh
	//auto t1 = std::chrono::high_resolution_clock::now();
	generateChunkMesh(*newChunk);
	//auto t2 = std::chrono::high_resolution_clock::now();
	//auto duration = std::chrono::duration_cast<std::chrono::microseconds>(t2 - t1).count();
	//std::cout << duration << std::endl;

	chunks[{x, y}] = std::move(newChunk);
}

void world::deleteChunk(int x, int y) {
	auto it = chunks.find({ x, y });
	if (it != chunks.end()) {
		glDeleteVertexArrays(1, &(it->second->VAO));
		glDeleteBuffers(1, &(it->second->SSBO));
		chunks.erase(it);
	}
	existingChunks.erase({ x, y });
}

float world::getHeight(int x, int y) const {
	if (x < 0 || y < 0 || x >= MAP_WIDTH || y >= MAP_LENGTH) return NO_DATA;
	return heightMap[get2dCoordMap(x, y)];
}
