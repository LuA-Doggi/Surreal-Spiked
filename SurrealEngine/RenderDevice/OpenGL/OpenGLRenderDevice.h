#pragma once

#include <memory>
#include <deque>

#include "RenderDevice/RenderDevice.h"

#include "GLShaderManager.h"
#include "GLFramebufferManager.h"
#include "GLDrawCommand.h"

#include <GL/glew.h>

#include "UObject/ULevel.h"

typedef struct
{
	GLfloat Position[3];
	GLfloat TextureUV[2];
	GLfloat LightMapUV[2];
	GLfloat Color[4];
} Vertex;


class OpenGLRenderDevice : public RenderDevice
{

public:
	OpenGLRenderDevice(GameWindow* InWindow);
	~OpenGLRenderDevice();

	void Flush(bool AllowPrecache) override; // free all resources

	bool bindTexture(FTextureInfo *texture, uint32_t polyFlags = 0, int textureUnit = 0);

	void DrawTile(
		FSceneNode* Frame, 
		FTextureInfo& Info, 
		float X, 
		float Y, 
		float XL, 
		float YL, 
		float U, 
		float V, 
		float UL, 
		float VL, 
		float Z, 
		vec4 Color, 
		vec4 Fog, 
		uint32_t PolyFlags
	) override; // draw 2d cards on screen

	void Lock(
		vec4 FlashScale,
		vec4 FlashFog, 
		vec4 ScreenClear
	) override; // Pre render screen clear
	
	void Unlock(bool Blit) override;

	bool Exec(std::string Cmd, OutputDevice& Ar) override;
	void DrawComplexSurface(FSceneNode* Frame, FSurfaceInfo& Surface, FSurfaceFacet& Facet) override;
	void DrawGouraudPolygon(FSceneNode* Frame, FTextureInfo& Info, const GouraudVertex* Pts, int NumPts, uint32_t PolyFlags) override;
	void Draw3DLine(FSceneNode* Frame, vec4 Color, vec3 P1, vec3 P2) override;
	void Draw2DLine(FSceneNode* Frame, vec4 Color, vec3 P1, vec3 P2) override;
	void Draw2DPoint(FSceneNode* Frame, vec4 Color, float X1, float Y1, float X2, float Y2, float Z) override;
	void ClearZ(FSceneNode* Frame) override;
	void ReadPixels(FColor* Pixels) override;
	void EndFlash() override;
	void SetSceneNode(FSceneNode* Frame) override;
	void PrecacheTexture(FTextureInfo& Info, uint32_t PolyFlags) override;
	bool SupportsTextureFormat(TextureFormat Format) override;
	void UpdateTextureRect(FTextureInfo& Info, int U, int V, int UL, int VL) override;
private:

	GLuint vbo;
	GLuint fbo = 0;
	GLuint fboDepthBufferTexture = 0;
	GLuint fboTexture = 0;
	int framebufferWidth = 0;
	int framebufferHeight = 0;
	GLint complexVertex = -1;
	GLint complexUV = -1;
	GLint complexColor = -1;
	GLint complexTexture = -1;
	GLint complexLightmap = -1;
	GLint complexProjection = -1;
	GLint complexAlphaTest = -1;
	GLint complexHasLightmap = -1;
	GLint complexLightmapUV = -1;
	GLint complexLightmapMultiplier = -1;
	GLint tileVertex = -1;
	GLint tileUV = -1;
	GLint tileTexture = -1;
	GLint tileColor = -1;
	GLint tileAlphaTest = -1;

	void drawVerticesForTexture(FSurfaceInfo& Surface, std::vector<Vertex> *verticesVector);
	void flushGouraudBatch();
	void flushTileBatch();

	void initializeAndBindFramebufferTexture();
	void clearFbo();
	void drawComplexSurfaceToTexture(FSurfaceInfo &Surface, FSurfaceFacet &Facet);
	void drawFramebufferTextureOnScreen();
	void setPolyFlags(uint32_t PolyFlags);

	FSceneNode* CurrentFrame = nullptr;

	float Aspect;
	std::vector<Vertex> vertexScratch;
	std::vector<Vertex> gouraudBatchVertices;
	FTextureInfo gouraudBatchTexture;
	uint32_t gouraudBatchPolyFlags = 0;
	bool gouraudBatchActive = false;
	std::vector<Vertex> tileBatchVertices;
	FTextureInfo tileBatchTexture;
	vec4 tileBatchColor;
	uint32_t tileBatchPolyFlags = 0;
	bool tileBatchActive = false;
	uint64_t frameSurfaceDrawCalls = 0;
	uint64_t frameTileDrawCalls = 0;
	uint64_t frameGouraudDrawCalls = 0;
	uint64_t frameVertices = 0;
	uint64_t frameTextureUploads = 0;

	std::unique_ptr<GLFrameBufferManager> Framebuffers;
	std::unique_ptr<GLShaderManager> Shaders;
	std::deque<GLDrawCommand> CommandBuffer;
};