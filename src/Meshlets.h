#pragma once
#include <Compiler/pstdint.h>
#include <vector>
#include <unordered_map>
#include <fwd.hpp>
#include "Mesh.h"

struct Meshlet
{
	uint32_t vertices[64];
	uint32_t triangles[126 * 3];
	uint32_t verticesCount;
	uint32_t trianglesCount;
};

struct MeshletGPU
{
	uint32_t verticesCount;
	uint32_t trianglesCount;
	uint32_t vertexOffset;
	uint32_t triangleOffset;
};

struct MeshletDescription
{
	GLuint MeshletGPUSSBO;
	GLuint verticesSSBO;
	GLuint verticesIndicesSSBO;
	GLuint triangleIndicesSSBO;

	void setup(std::vector<Vertex>& vertices,
		std::vector<MeshletGPU>& meshletsDescriptors,
		std::vector<uint32_t>& verticesIndices,
		std::vector<uint32_t>& trianglesIndices)
	{
		glGenBuffers(1, &verticesSSBO);
		glBindBuffer(GL_SHADER_STORAGE_BUFFER, verticesSSBO);
		glBufferData(GL_SHADER_STORAGE_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);

		glGenBuffers(1, &MeshletGPUSSBO);
		glBindBuffer(GL_SHADER_STORAGE_BUFFER, MeshletGPUSSBO);
		glBufferData(GL_SHADER_STORAGE_BUFFER, meshletsDescriptors.size() * sizeof(MeshletGPU), meshletsDescriptors.data(), GL_STATIC_DRAW);

		glGenBuffers(1, &verticesIndicesSSBO);
		glBindBuffer(GL_SHADER_STORAGE_BUFFER, verticesIndicesSSBO);
		glBufferData(GL_SHADER_STORAGE_BUFFER, verticesIndices.size() * sizeof(uint32_t), verticesIndices.data(), GL_STATIC_DRAW);

		glGenBuffers(1, &triangleIndicesSSBO);
		glBindBuffer(GL_SHADER_STORAGE_BUFFER, triangleIndicesSSBO);
		glBufferData(GL_SHADER_STORAGE_BUFFER, trianglesIndices.size() * sizeof(uint32_t), trianglesIndices.data(), GL_STATIC_DRAW);

		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, verticesSSBO);
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, MeshletGPUSSBO);
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, verticesIndicesSSBO);
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, triangleIndicesSSBO);
	}

};

std::vector<Meshlet> buildMeshlet(std::vector<Vertex>& vertices, std::vector<uint32_t>& indices )
{
	std::vector<Meshlet> meshlets;
	Meshlet currentMeshlet = {};
	std::unordered_map<uint32_t, uint32_t> globalVertexIndicesToLocalVertexIndices;

	
	for ( size_t index = 0; index + 2 < indices.size(); index += 3)
	{
		uint8_t newVertex = 0;
		for (int v = 0; v < 3; v++)
		{
			uint32_t globalIndex = indices[index + v];
			if (globalVertexIndicesToLocalVertexIndices.find(globalIndex) == globalVertexIndicesToLocalVertexIndices.end())
			{
				newVertex++;
			}
		}

		bool enoughVerticesSpace = currentMeshlet.verticesCount + newVertex < 64;
		bool enoughTriangleSpace = currentMeshlet.trianglesCount + 1 < 126;

		if (!enoughTriangleSpace || !enoughVerticesSpace)
		{
			meshlets.push_back(currentMeshlet);
			currentMeshlet = {};
			globalVertexIndicesToLocalVertexIndices.clear();
		}

		for (size_t v = 0; v < 3; v++)
		{
			uint32_t globalIndex = indices[index + v];
			if (globalVertexIndicesToLocalVertexIndices.find(globalIndex) == globalVertexIndicesToLocalVertexIndices.end())
			{
				globalVertexIndicesToLocalVertexIndices[globalIndex] = currentMeshlet.verticesCount;
				currentMeshlet.vertices[currentMeshlet.verticesCount] = globalIndex;
				currentMeshlet.verticesCount++;
			}
			currentMeshlet.triangles[currentMeshlet.trianglesCount * 3 + v] = globalVertexIndicesToLocalVertexIndices[globalIndex];
		}

		currentMeshlet.trianglesCount++;
	}

	if ( currentMeshlet.trianglesCount > 0 )
	{
		meshlets.push_back(currentMeshlet);
	}

	return meshlets;
}

//Void for now but probably need to return some kind of custom struct maybe
void buildMeshletGPU(std::vector<Meshlet> meshlets,
	std::vector<MeshletGPU>& outDescriptors,
	std::vector<uint32_t>& outVertices,
	std::vector<uint32_t>& outTriangles)
{
	for ( const auto& meshlet : meshlets)
	{
		MeshletGPU meshletGPU = {};
		meshletGPU.trianglesCount = meshlet.trianglesCount;
		meshletGPU.verticesCount = meshlet.verticesCount;
		meshletGPU.vertexOffset = outVertices.size();
		meshletGPU.triangleOffset = outTriangles.size();
		outDescriptors.push_back(meshletGPU);

		outVertices.insert(outVertices.end(), meshlet.vertices, meshlet.vertices + meshlet.verticesCount );
		outTriangles.insert(outTriangles.end(), meshlet.triangles, meshlet.triangles + meshlet.trianglesCount * 3 );
	}
}