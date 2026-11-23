#version 430 core

//heights of the chunk's
layout(std430, binding = 0) buffer VertexDataBuffer {
    float heights[];
};

//must match CHUNK_LENGTH in world.h !!!!!!!!!!
const int CHUNK_LENGTH = 32;
const int CHUNK_VERTEX_LENGTH = CHUNK_LENGTH + 1;

//heights of cell corners (x0y0, x1y0, x0y1, x1y1)
out vec4 v_cornerHeights;

void main()
{
	int x = gl_VertexID % CHUNK_LENGTH;
	int y = gl_VertexID / CHUNK_LENGTH;
	int i = x + CHUNK_VERTEX_LENGTH * y;

	v_cornerHeights = vec4(heights[i], heights[i + 1], heights[i + CHUNK_VERTEX_LENGTH], heights[i + CHUNK_VERTEX_LENGTH + 1]);

	//world y is height
	gl_Position = vec4(float(x), 0.0, float(y), 1.0);
}
