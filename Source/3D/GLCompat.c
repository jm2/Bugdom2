//
// GLCompat.c
// Bugdom 2
//
// Fixed-function OpenGL 1.x emulation on top of OpenGL ES 3.0 and desktop
// OpenGL 3.3/4.1 core profiles. See glcompat.h for the overview.
//
// Design notes:
//  - Legacy state (lighting, fog, texture environments, texgen, alpha test,
//    matrix stacks, client arrays, current vertex attributes) is shadowed here.
//  - Each draw derives a 32-bit key from that state and fetches (or compiles)
//    a matching program from a small cache. Uniforms are re-uploaded to a
//    program only when the state group they belong to has changed since that
//    program last saw it.
//  - Immediate mode (glBegin/glEnd) and client-side vertex arrays are copied
//    into a streamed ring vertex/index buffer. GL_QUADS, GL_QUAD_STRIP and
//    GL_POLYGON are converted to triangle lists/strips/fans.
//  - Texture uploads are normalized to formats every target accepts
//    (RGBA8, or RGB5_A1 for 16-bit sources), with BGRA swizzling done on the
//    CPU and alpha forced opaque for RGB internal formats.
//

#define GLC_IMPLEMENTATION 1
#include "glcompat.h"

#if B2_GLCOMPAT

#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define GLC_PI 3.14159265358979323846

/****************************/
/*       GL LOADER          */
/****************************/

#if B2_GL_LOADER

#define GLC_PROC_LIST(X)																\
	X(PFNGLACTIVETEXTUREPROC,				glActiveTexture)							\
	X(PFNGLGENBUFFERSPROC,					glGenBuffers)								\
	X(PFNGLDELETEBUFFERSPROC,				glDeleteBuffers)							\
	X(PFNGLBINDBUFFERPROC,					glBindBuffer)								\
	X(PFNGLBUFFERDATAPROC,					glBufferData)								\
	X(PFNGLBUFFERSUBDATAPROC,				glBufferSubData)							\
	X(PFNGLGENVERTEXARRAYSPROC,				glGenVertexArrays)							\
	X(PFNGLDELETEVERTEXARRAYSPROC,			glDeleteVertexArrays)						\
	X(PFNGLBINDVERTEXARRAYPROC,				glBindVertexArray)							\
	X(PFNGLENABLEVERTEXATTRIBARRAYPROC,		glEnableVertexAttribArray)					\
	X(PFNGLDISABLEVERTEXATTRIBARRAYPROC,	glDisableVertexAttribArray)					\
	X(PFNGLVERTEXATTRIBPOINTERPROC,			glVertexAttribPointer)						\
	X(PFNGLVERTEXATTRIB4FPROC,				glVertexAttrib4f)							\
	X(PFNGLCREATESHADERPROC,				glCreateShader)								\
	X(PFNGLDELETESHADERPROC,				glDeleteShader)								\
	X(PFNGLSHADERSOURCEPROC,				glShaderSource)								\
	X(PFNGLCOMPILESHADERPROC,				glCompileShader)							\
	X(PFNGLGETSHADERIVPROC,					glGetShaderiv)								\
	X(PFNGLGETSHADERINFOLOGPROC,			glGetShaderInfoLog)							\
	X(PFNGLCREATEPROGRAMPROC,				glCreateProgram)							\
	X(PFNGLDELETEPROGRAMPROC,				glDeleteProgram)							\
	X(PFNGLATTACHSHADERPROC,				glAttachShader)								\
	X(PFNGLBINDATTRIBLOCATIONPROC,			glBindAttribLocation)						\
	X(PFNGLLINKPROGRAMPROC,					glLinkProgram)								\
	X(PFNGLUSEPROGRAMPROC,					glUseProgram)								\
	X(PFNGLGETPROGRAMIVPROC,				glGetProgramiv)								\
	X(PFNGLGETPROGRAMINFOLOGPROC,			glGetProgramInfoLog)						\
	X(PFNGLGETUNIFORMLOCATIONPROC,			glGetUniformLocation)						\
	X(PFNGLUNIFORM1IPROC,					glUniform1i)								\
	X(PFNGLUNIFORM1FPROC,					glUniform1f)								\
	X(PFNGLUNIFORM4FVPROC,					glUniform4fv)								\
	X(PFNGLUNIFORMMATRIX3FVPROC,			glUniformMatrix3fv)							\
	X(PFNGLUNIFORMMATRIX4FVPROC,			glUniformMatrix4fv)							\
	X(PFNGLGENQUERIESPROC,					glGenQueries)								\
	X(PFNGLDELETEQUERIESPROC,				glDeleteQueries)							\
	X(PFNGLBEGINQUERYPROC,					glBeginQuery)								\
	X(PFNGLENDQUERYPROC,					glEndQuery)									\
	X(PFNGLGETQUERYOBJECTUIVPROC,			glGetQueryObjectuiv)

#define GLC_DECLARE_PROC(type, name) static type glc_##name = NULL;
GLC_PROC_LIST(GLC_DECLARE_PROC)
#undef GLC_DECLARE_PROC

#define glActiveTexture				glc_glActiveTexture
#define glGenBuffers				glc_glGenBuffers
#define glDeleteBuffers				glc_glDeleteBuffers
#define glBindBuffer				glc_glBindBuffer
#define glBufferData				glc_glBufferData
#define glBufferSubData				glc_glBufferSubData
#define glGenVertexArrays			glc_glGenVertexArrays
#define glDeleteVertexArrays		glc_glDeleteVertexArrays
#define glBindVertexArray			glc_glBindVertexArray
#define glEnableVertexAttribArray	glc_glEnableVertexAttribArray
#define glDisableVertexAttribArray	glc_glDisableVertexAttribArray
#define glVertexAttribPointer		glc_glVertexAttribPointer
#define glVertexAttrib4f			glc_glVertexAttrib4f
#define glCreateShader				glc_glCreateShader
#define glDeleteShader				glc_glDeleteShader
#define glShaderSource				glc_glShaderSource
#define glCompileShader				glc_glCompileShader
#define glGetShaderiv				glc_glGetShaderiv
#define glGetShaderInfoLog			glc_glGetShaderInfoLog
#define glCreateProgram				glc_glCreateProgram
#define glDeleteProgram				glc_glDeleteProgram
#define glAttachShader				glc_glAttachShader
#define glBindAttribLocation		glc_glBindAttribLocation
#define glLinkProgram				glc_glLinkProgram
#define glUseProgram				glc_glUseProgram
#define glGetProgramiv				glc_glGetProgramiv
#define glGetProgramInfoLog			glc_glGetProgramInfoLog
#define glGetUniformLocation		glc_glGetUniformLocation
#define glUniform1i					glc_glUniform1i
#define glUniform1f					glc_glUniform1f
#define glUniform4fv				glc_glUniform4fv
#define glUniformMatrix3fv			glc_glUniformMatrix3fv
#define glUniformMatrix4fv			glc_glUniformMatrix4fv
#define glGenQueries				glc_glGenQueries
#define glDeleteQueries				glc_glDeleteQueries
#define glBeginQuery				glc_glBeginQuery
#define glEndQuery					glc_glEndQuery
#define glGetQueryObjectuiv			glc_glGetQueryObjectuiv

static void GLC_LoadFunctions(void)
{
#define GLC_LOAD_PROC(type, name)												\
	glc_##name = (type) SDL_GL_GetProcAddress(#name);							\
	if (!glc_##name)															\
	{																			\
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Bugdom 2",				\
			"Your graphics driver does not provide " #name ".\n"				\
			"Bugdom 2 requires OpenGL 3.3.", NULL);								\
		exit(1);																\
	}
	GLC_PROC_LIST(GLC_LOAD_PROC)
#undef GLC_LOAD_PROC
}

#endif // B2_GL_LOADER

#ifndef GL_ANY_SAMPLES_PASSED
#define GL_ANY_SAMPLES_PASSED 0x8C2F
#endif
#ifndef GL_ALIASED_LINE_WIDTH_RANGE
#define GL_ALIASED_LINE_WIDTH_RANGE 0x846E
#endif

/****************************/
/*    CONSTANTS & TYPES     */
/****************************/

enum
{
	kMatrixStackDepth	= 32,
	kNumTexUnits		= 2,
	kMaxLights			= 8,
	kMaxShaderLights	= 4,
	kMaxPrograms		= 128,
	kStreamVBOSize		= 8 * 1024 * 1024,
	kStreamIBOSize		= 2 * 1024 * 1024,
};

enum
{
	ATTR_POSITION	= 0,
	ATTR_NORMAL		= 1,
	ATTR_COLOR		= 2,
	ATTR_TEXCOORD0	= 3,
	ATTR_TEXCOORD1	= 4,
	NUM_ATTRS
};

enum
{
	MATRIX_MODELVIEW	= 0,
	MATRIX_PROJECTION	= 1,
	MATRIX_TEXTURE0		= 2,	// +unit
	NUM_MATRIX_STACKS	= 2 + kNumTexUnits
};

// Shader key fields
enum
{
	ENV_MODULATE	= 0,
	ENV_REPLACE		= 1,
	ENV_DECAL		= 2,
	ENV_ADD			= 3,
	ENV_BLEND		= 4,
	ENV_COMBINE		= 5,
};

enum
{
	COMBINE_REPLACE		= 0,
	COMBINE_MODULATE	= 1,
	COMBINE_ADD			= 2,
	COMBINE_ADD_SIGNED	= 3,
};

enum
{
	FOGMODE_OFF		= 0,
	FOGMODE_LINEAR	= 1,
	FOGMODE_EXP		= 2,
	FOGMODE_EXP2	= 3,
};

enum
{
	COLORMAT_OFF					= 0,
	COLORMAT_AMBIENT_AND_DIFFUSE	= 1,
	COLORMAT_DIFFUSE				= 2,
	COLORMAT_AMBIENT				= 3,
	COLORMAT_EMISSION				= 4,
};

#define KEY_LIGHTING		(1u << 0)
#define KEY_TWOSIDE			(1u << 1)
#define KEY_COLORMAT_SHIFT	2			// 3 bits
#define KEY_FOG_SHIFT		5			// 2 bits
#define KEY_ALPHA_SHIFT		7			// 3 bits (0 = no alpha test)
#define KEY_UNIT_SHIFT(u)	(10 + 11 * (u))
// per unit: enabled(1) env(3) combineRGB(2) combineAlpha(2) texgen(1) = 9 bits
#define UNITKEY_ENABLED		(1u << 0)
#define UNITKEY_ENV_SHIFT	1
#define UNITKEY_CRGB_SHIFT	4
#define UNITKEY_CA_SHIFT	6
#define UNITKEY_TEXGEN		(1u << 8)

// Uniform groups (generation-tracked)
enum
{
	GROUP_TRANSFORM = 0,
	GROUP_TEXMATRIX,
	GROUP_LIGHTS,
	GROUP_MATERIAL,
	GROUP_FOG,
	GROUP_ALPHA,
	GROUP_TEXENV,
	NUM_GROUPS
};

typedef struct { float m[16]; } Mat4;

typedef struct
{
	bool			enabled;
	GLint			size;
	GLenum			type;
	GLsizei			stride;
	const void*		pointer;
} ClientArray;

typedef struct
{
	float			pos[3];
	float			normal[3];
	float			color[4];
	float			tex0[2];
	float			tex1[2];
} ImmVertex;

typedef struct
{
	uint32_t		key;
	GLuint			program;
	uint32_t		gen[NUM_GROUPS];

	GLint			uMVP;
	GLint			uModelView;
	GLint			uNormalMatrix;
	GLint			uTexMatrix[kNumTexUnits];
	GLint			uNumLights;
	GLint			uLightPos;
	GLint			uLightAmbient;
	GLint			uLightDiffuse;
	GLint			uSceneAmbient;
	GLint			uMatAmbient;
	GLint			uMatDiffuse;
	GLint			uMatEmission;
	GLint			uFogColor;
	GLint			uFogParams;
	GLint			uAlphaRef;
	GLint			uEnvColor[kNumTexUnits];
} Program;

typedef struct
{
	bool			enabled;
	float			position[4];		// eye space
	float			ambient[4];
	float			diffuse[4];
	float			specular[4];
} Light;

typedef struct
{
	bool			texture2D;
	bool			texGenS;
	bool			texGenT;
	GLenum			envMode;
	GLenum			combineRGB;
	GLenum			combineAlpha;
	GLenum			texGenModeS;
	GLenum			texGenModeT;
	float			envColor[4];
	float			currentTexCoord[4];
} TexUnit;

static struct
{
	bool			initialized;

			/* MATRICES */

	Mat4			stacks[NUM_MATRIX_STACKS][kMatrixStackDepth];
	int				stackTop[NUM_MATRIX_STACKS];
	int				matrixMode;			// index into stacks
	uint32_t		mvGen;				// bumped whenever modelview or projection changes
	uint32_t		texMatGen;
	uint32_t		derivedGen;			// mvGen value the derived matrices were computed for
	Mat4			mvp;
	float			normalMatrix[9];

			/* CAPABILITIES */

	bool			lighting;
	bool			colorMaterial;
	bool			normalize;
	bool			rescaleNormal;
	bool			fog;
	bool			alphaTest;
	bool			blend;
	bool			cullFace;
	bool			depthTest;
	bool			twoSide;
	GLenum			colorMaterialMode;

			/* LIGHTS & MATERIAL */

	Light			lights[kMaxLights];
	float			sceneAmbient[4];
	float			matAmbient[4];
	float			matDiffuse[4];
	float			matSpecular[4];
	float			matEmission[4];
	float			matShininess;

			/* FOG */

	GLenum			fogMode;
	float			fogStart;
	float			fogEnd;
	float			fogDensity;
	float			fogColor[4];

			/* ALPHA TEST */

	GLenum			alphaFunc;
	float			alphaRef;

			/* TEXTURING */

	TexUnit			units[kNumTexUnits];
	int				activeUnit;
	int				clientActiveUnit;

			/* MISC SHADOWED STATE */

	GLenum			blendSrc;
	GLenum			blendDst;
	GLboolean		depthWriteMask;
	GLboolean		colorMask[4];
	GLint			unpackAlignment;
	GLint			unpackRowLength;
	float			lineWidthRange[2];

			/* CURRENT ATTRIBUTES */

	float			currentColor[4];
	float			currentNormal[3];

			/* CLIENT ARRAYS */

	ClientArray		vertexArray;
	ClientArray		normalArray;
	ClientArray		colorArray;
	ClientArray		texCoordArray[kNumTexUnits];

			/* IMMEDIATE MODE */

	bool			inBeginEnd;
	GLenum			immMode;
	ImmVertex*		immVerts;
	int				immCount;
	int				immCapacity;
	ImmVertex*		immScratch;
	int				immScratchCapacity;

			/* GL OBJECTS */

	GLuint			vao;
	GLuint			streamVBO;
	size_t			streamVBOOffset;
	GLuint			streamIBO;
	size_t			streamIBOOffset;
	bool			attribArrayEnabled[NUM_ATTRS];
	GLuint			boundArrayBuffer;

			/* PROGRAMS */

	Program			programs[kMaxPrograms];
	int				numPrograms;
	Program*		currentProgram;
	uint32_t		groupGen[NUM_GROUPS];

			/* DEPTH PROBE */

	GLuint			probeProgram;
	GLint			probeUPos;
	GLuint			probeQueries[2];
	bool			probePending[2];
	int				probeNext;

			/* SCRATCH FOR TEXTURE CONVERSION */

	void*			convBuffer;
	size_t			convBufferSize;
} gGLC;

/****************************/
/*      MATRIX MATH         */
/****************************/

static void Mat4_Identity(Mat4* m)
{
	memset(m, 0, sizeof(*m));
	m->m[0] = m->m[5] = m->m[10] = m->m[15] = 1;
}

// out = a * b (column-major, like OpenGL)
static void Mat4_Mul(Mat4* out, const Mat4* a, const Mat4* b)
{
	Mat4 r;
	for (int c = 0; c < 4; c++)
	{
		for (int row = 0; row < 4; row++)
		{
			r.m[c*4+row] =
				a->m[0*4+row] * b->m[c*4+0] +
				a->m[1*4+row] * b->m[c*4+1] +
				a->m[2*4+row] * b->m[c*4+2] +
				a->m[3*4+row] * b->m[c*4+3];
		}
	}
	*out = r;
}

static void Mat4_TransformVec4(const Mat4* m, const float* v, float* out)
{
	float r[4];
	for (int row = 0; row < 4; row++)
	{
		r[row] = m->m[0*4+row] * v[0]
			   + m->m[1*4+row] * v[1]
			   + m->m[2*4+row] * v[2]
			   + m->m[3*4+row] * v[3];
	}
	memcpy(out, r, sizeof(r));
}

// Inverse-transpose of the upper 3x3, column-major output
static void Mat4_NormalMatrix(const Mat4* mv, float* out)
{
	const float* m = mv->m;
	float a = m[0], b = m[4], c = m[8];
	float d = m[1], e = m[5], f = m[9];
	float g = m[2], h = m[6], i = m[10];

	float A =  (e*i - f*h);
	float B = -(d*i - f*g);
	float C =  (d*h - e*g);
	float D = -(b*i - c*h);
	float E =  (a*i - c*g);
	float F = -(a*h - b*g);
	float G =  (b*f - c*e);
	float H = -(a*f - c*d);
	float I =  (a*e - b*d);

	float det = a*A + b*B + c*C;
	float invDet = (fabsf(det) > 1e-20f) ? (1.0f / det) : 0.0f;

	// inverse = (1/det) * adjugate, where adjugate = cofactor^T
	// normal matrix = inverse^T = (1/det) * cofactor
	// cofactor matrix rows: [A B C; D E F; G H I]; store column-major
	out[0] = A * invDet;	out[3] = B * invDet;	out[6] = C * invDet;
	out[1] = D * invDet;	out[4] = E * invDet;	out[7] = F * invDet;
	out[2] = G * invDet;	out[5] = H * invDet;	out[8] = I * invDet;
}

static Mat4* CurrentMatrix(void)
{
	int s = gGLC.matrixMode;
	return &gGLC.stacks[s][gGLC.stackTop[s]];
}

static void MatrixChanged(int stack)
{
	if (stack == MATRIX_MODELVIEW || stack == MATRIX_PROJECTION)
		gGLC.mvGen++;
	else
		gGLC.texMatGen++;
}

static void MultCurrent(const Mat4* rhs)
{
	Mat4* top = CurrentMatrix();
	Mat4_Mul(top, top, rhs);
	MatrixChanged(gGLC.matrixMode);
}

/****************************/
/*      STATE DEFAULTS      */
/****************************/

static void Vec4Set(float* v, float a, float b, float c, float d)
{
	v[0] = a; v[1] = b; v[2] = c; v[3] = d;
}

static void ResetState(void)
{
	for (int s = 0; s < NUM_MATRIX_STACKS; s++)
	{
		gGLC.stackTop[s] = 0;
		Mat4_Identity(&gGLC.stacks[s][0]);
	}
	gGLC.matrixMode = MATRIX_MODELVIEW;
	gGLC.mvGen = 1;
	gGLC.texMatGen = 1;
	gGLC.derivedGen = 0;

	gGLC.lighting = false;
	gGLC.colorMaterial = false;
	gGLC.colorMaterialMode = GL_AMBIENT_AND_DIFFUSE;
	gGLC.normalize = false;
	gGLC.rescaleNormal = false;
	gGLC.fog = false;
	gGLC.alphaTest = false;
	gGLC.blend = false;
	gGLC.cullFace = false;
	gGLC.depthTest = false;
	gGLC.twoSide = false;

	for (int i = 0; i < kMaxLights; i++)
	{
		Light* l = &gGLC.lights[i];
		l->enabled = false;
		Vec4Set(l->position, 0, 0, 1, 0);
		Vec4Set(l->ambient, 0, 0, 0, 1);
		if (i == 0)
		{
			Vec4Set(l->diffuse, 1, 1, 1, 1);
			Vec4Set(l->specular, 1, 1, 1, 1);
		}
		else
		{
			Vec4Set(l->diffuse, 0, 0, 0, 1);
			Vec4Set(l->specular, 0, 0, 0, 1);
		}
	}
	Vec4Set(gGLC.sceneAmbient, 0.2f, 0.2f, 0.2f, 1);
	Vec4Set(gGLC.matAmbient, 0.2f, 0.2f, 0.2f, 1);
	Vec4Set(gGLC.matDiffuse, 0.8f, 0.8f, 0.8f, 1);
	Vec4Set(gGLC.matSpecular, 0, 0, 0, 1);
	Vec4Set(gGLC.matEmission, 0, 0, 0, 1);
	gGLC.matShininess = 0;

	gGLC.fogMode = GL_EXP;
	gGLC.fogStart = 0;
	gGLC.fogEnd = 1;
	gGLC.fogDensity = 1;
	Vec4Set(gGLC.fogColor, 0, 0, 0, 0);

	gGLC.alphaFunc = GL_ALWAYS;
	gGLC.alphaRef = 0;

	for (int u = 0; u < kNumTexUnits; u++)
	{
		TexUnit* tu = &gGLC.units[u];
		memset(tu, 0, sizeof(*tu));
		tu->envMode = GL_MODULATE;
		tu->combineRGB = GL_MODULATE;
		tu->combineAlpha = GL_MODULATE;
		tu->texGenModeS = GL_EYE_LINEAR;
		tu->texGenModeT = GL_EYE_LINEAR;
		Vec4Set(tu->currentTexCoord, 0, 0, 0, 1);
	}
	gGLC.activeUnit = 0;
	gGLC.clientActiveUnit = 0;

	gGLC.blendSrc = GL_ONE;
	gGLC.blendDst = GL_ZERO;
	gGLC.depthWriteMask = GL_TRUE;
	gGLC.colorMask[0] = gGLC.colorMask[1] = gGLC.colorMask[2] = gGLC.colorMask[3] = GL_TRUE;
	gGLC.unpackAlignment = 4;
	gGLC.unpackRowLength = 0;

	Vec4Set(gGLC.currentColor, 1, 1, 1, 1);
	gGLC.currentNormal[0] = 0;
	gGLC.currentNormal[1] = 0;
	gGLC.currentNormal[2] = 1;

	memset(&gGLC.vertexArray, 0, sizeof(ClientArray));
	memset(&gGLC.normalArray, 0, sizeof(ClientArray));
	memset(&gGLC.colorArray, 0, sizeof(ClientArray));
	memset(gGLC.texCoordArray, 0, sizeof(gGLC.texCoordArray));

	gGLC.inBeginEnd = false;
	gGLC.immCount = 0;

	for (int g = 0; g < NUM_GROUPS; g++)
		gGLC.groupGen[g] = 1;
}

static inline void BumpGroup(int group)
{
	gGLC.groupGen[group]++;
}

/****************************/
/*         SHADERS          */
/****************************/

#if B2_GLES
static const char* kShaderHeader =
	"#version 300 es\n"
	"precision highp float;\n"
	"precision highp int;\n";
#else
static const char* kShaderHeader =
	"#version 330 core\n";
#endif

static const char* kVertexShaderBody =
	"in vec4 aPosition;\n"
	"in vec3 aNormal;\n"
	"in vec4 aColor;\n"
	"in vec4 aTexCoord0;\n"
	"in vec4 aTexCoord1;\n"
	"uniform mat4 uMVP;\n"
	"uniform mat4 uModelView;\n"
	"uniform mat3 uNormalMatrix;\n"
	"uniform mat4 uTexMatrix0;\n"
	"uniform mat4 uTexMatrix1;\n"
	"#if LIGHTING\n"
	"uniform int uNumLights;\n"
	"uniform vec4 uLightPos[4];\n"
	"uniform vec4 uLightAmbient[4];\n"
	"uniform vec4 uLightDiffuse[4];\n"
	"uniform vec4 uSceneAmbient;\n"
	"uniform vec4 uMatAmbient;\n"
	"uniform vec4 uMatDiffuse;\n"
	"uniform vec4 uMatEmission;\n"
	"#endif\n"
	"out vec4 vColor;\n"
	"#if TWOSIDE\n"
	"out vec4 vBackColor;\n"
	"#endif\n"
	"#if TEX0\n"
	"out vec2 vTexCoord0;\n"
	"#endif\n"
	"#if TEX1\n"
	"out vec2 vTexCoord1;\n"
	"#endif\n"
	"#if FOGMODE\n"
	"out float vFogDist;\n"
	"#endif\n"
	"\n"
	"#if LIGHTING\n"
	"vec4 Light(vec3 n, vec3 eyePos, vec4 matAmbient, vec4 matDiffuse, vec4 matEmission)\n"
	"{\n"
	"	vec3 c = matEmission.rgb + matAmbient.rgb * uSceneAmbient.rgb;\n"
	"	for (int i = 0; i < 4; i++)\n"
	"	{\n"
	"		if (i >= uNumLights) break;\n"
	"		vec3 L = (uLightPos[i].w == 0.0) ? uLightPos[i].xyz : normalize(uLightPos[i].xyz - eyePos);\n"
	"		float d = max(dot(n, L), 0.0);\n"
	"		c += matAmbient.rgb * uLightAmbient[i].rgb + d * matDiffuse.rgb * uLightDiffuse[i].rgb;\n"
	"	}\n"
	"	return vec4(clamp(c, 0.0, 1.0), clamp(matDiffuse.a, 0.0, 1.0));\n"
	"}\n"
	"#endif\n"
	"\n"
	"vec2 SphereMap(vec3 eyePos, vec3 n)\n"
	"{\n"
	"	vec3 u = normalize(eyePos);\n"
	"	vec3 r = u - 2.0 * n * dot(n, u);\n"
	"	float m = 2.0 * sqrt(r.x*r.x + r.y*r.y + (r.z+1.0)*(r.z+1.0));\n"
	"	return (m > 0.0) ? (r.xy / m + 0.5) : vec2(0.5);\n"
	"}\n"
	"\n"
	"void main()\n"
	"{\n"
	"	vec4 eye = uModelView * aPosition;\n"
	"	gl_Position = uMVP * aPosition;\n"
	"	vec3 n = uNormalMatrix * aNormal;\n"
	"	float nl = length(n);\n"
	"	n = (nl > 0.0) ? (n / nl) : vec3(0.0, 0.0, 1.0);\n"
	"#if LIGHTING\n"
	"	vec4 mA = uMatAmbient;\n"
	"	vec4 mD = uMatDiffuse;\n"
	"	vec4 mE = uMatEmission;\n"
	"	#if COLORMAT == 1\n"
	"	mA = aColor; mD = aColor;\n"
	"	#elif COLORMAT == 2\n"
	"	mD = aColor;\n"
	"	#elif COLORMAT == 3\n"
	"	mA = aColor;\n"
	"	#elif COLORMAT == 4\n"
	"	mE = aColor;\n"
	"	#endif\n"
	"	vColor = Light(n, eye.xyz, mA, mD, mE);\n"
	"	#if TWOSIDE\n"
	"	vBackColor = Light(-n, eye.xyz, mA, mD, mE);\n"
	"	#endif\n"
	"#else\n"
	"	vColor = clamp(aColor, 0.0, 1.0);\n"
	"	#if TWOSIDE\n"
	"	vBackColor = vColor;\n"
	"	#endif\n"
	"#endif\n"
	"#if TEX0\n"
	"	vec4 t0 = aTexCoord0;\n"
	"	#if TEXGEN0\n"
	"	t0 = vec4(SphereMap(eye.xyz, n), 0.0, 1.0);\n"
	"	#endif\n"
	"	t0 = uTexMatrix0 * t0;\n"
	"	vTexCoord0 = t0.xy / t0.w;\n"
	"#endif\n"
	"#if TEX1\n"
	"	vec4 t1 = aTexCoord1;\n"
	"	#if TEXGEN1\n"
	"	t1 = vec4(SphereMap(eye.xyz, n), 0.0, 1.0);\n"
	"	#endif\n"
	"	t1 = uTexMatrix1 * t1;\n"
	"	vTexCoord1 = t1.xy / t1.w;\n"
	"#endif\n"
	"#if FOGMODE\n"
	"	vFogDist = abs(eye.z);\n"
	"#endif\n"
	"}\n";

static const char* kFragmentShaderBody =
	"in vec4 vColor;\n"
	"#if TWOSIDE\n"
	"in vec4 vBackColor;\n"
	"#endif\n"
	"#if TEX0\n"
	"in vec2 vTexCoord0;\n"
	"uniform sampler2D uTexture0;\n"
	"uniform vec4 uEnvColor0;\n"
	"#endif\n"
	"#if TEX1\n"
	"in vec2 vTexCoord1;\n"
	"uniform sampler2D uTexture1;\n"
	"uniform vec4 uEnvColor1;\n"
	"#endif\n"
	"#if FOGMODE\n"
	"in float vFogDist;\n"
	"uniform vec4 uFogColor;\n"
	"uniform vec4 uFogParams;\n"		// start, end, density, 1/(end-start)
	"#endif\n"
	"#if ALPHAFUNC\n"
	"uniform float uAlphaRef;\n"
	"#endif\n"
	"out vec4 fragColor;\n"
	"\n"
	"vec4 TexEnv(vec4 prev, vec4 tex, vec4 envColor, int mode, int crgb, int calpha)\n"
	"{\n"
	"	vec4 c = prev;\n"
	"	if (mode == 0) { c = prev * tex; }\n"										// MODULATE
	"	else if (mode == 1) { c = tex; }\n"											// REPLACE
	"	else if (mode == 2) { c = vec4(mix(prev.rgb, tex.rgb, tex.a), prev.a); }\n"	// DECAL
	"	else if (mode == 3) { c = vec4(prev.rgb + tex.rgb, prev.a * tex.a); }\n"	// ADD
	"	else if (mode == 4) { c = vec4(mix(prev.rgb, envColor.rgb, tex.rgb), prev.a * tex.a); }\n"	// BLEND
	"	else\n"																		// COMBINE
	"	{\n"
	"		if (crgb == 0) c.rgb = tex.rgb;\n"
	"		else if (crgb == 1) c.rgb = tex.rgb * prev.rgb;\n"
	"		else if (crgb == 2) c.rgb = tex.rgb + prev.rgb;\n"
	"		else c.rgb = tex.rgb + prev.rgb - 0.5;\n"
	"		if (calpha == 0) c.a = tex.a;\n"
	"		else if (calpha == 1) c.a = tex.a * prev.a;\n"
	"		else if (calpha == 2) c.a = tex.a + prev.a;\n"
	"		else c.a = tex.a + prev.a - 0.5;\n"
	"	}\n"
	"	return clamp(c, 0.0, 1.0);\n"
	"}\n"
	"\n"
	"void main()\n"
	"{\n"
	"	vec4 c = vColor;\n"
	"#if TWOSIDE\n"
	"	if (!gl_FrontFacing) c = vBackColor;\n"
	"#endif\n"
	"#if TEX0\n"
	"	c = TexEnv(c, texture(uTexture0, vTexCoord0), uEnvColor0, ENV0, CRGB0, CALPHA0);\n"
	"#endif\n"
	"#if TEX1\n"
	"	c = TexEnv(c, texture(uTexture1, vTexCoord1), uEnvColor1, ENV1, CRGB1, CALPHA1);\n"
	"#endif\n"
	"#if FOGMODE == 1\n"
	"	float f = (uFogParams.y - vFogDist) * uFogParams.w;\n"
	"	c.rgb = mix(uFogColor.rgb, c.rgb, clamp(f, 0.0, 1.0));\n"
	"#elif FOGMODE == 2\n"
	"	float f = exp(-uFogParams.z * vFogDist);\n"
	"	c.rgb = mix(uFogColor.rgb, c.rgb, clamp(f, 0.0, 1.0));\n"
	"#elif FOGMODE == 3\n"
	"	float fd = uFogParams.z * vFogDist;\n"
	"	float f = exp(-fd * fd);\n"
	"	c.rgb = mix(uFogColor.rgb, c.rgb, clamp(f, 0.0, 1.0));\n"
	"#endif\n"
	"#if ALPHAFUNC == 1\n"
	"	discard;\n"
	"#elif ALPHAFUNC == 2\n"
	"	if (!(c.a < uAlphaRef)) discard;\n"
	"#elif ALPHAFUNC == 3\n"
	"	if (!(c.a == uAlphaRef)) discard;\n"
	"#elif ALPHAFUNC == 4\n"
	"	if (!(c.a <= uAlphaRef)) discard;\n"
	"#elif ALPHAFUNC == 5\n"
	"	if (!(c.a > uAlphaRef)) discard;\n"
	"#elif ALPHAFUNC == 6\n"
	"	if (!(c.a != uAlphaRef)) discard;\n"
	"#elif ALPHAFUNC == 7\n"
	"	if (!(c.a >= uAlphaRef)) discard;\n"
	"#endif\n"
	"	fragColor = c;\n"
	"}\n";

static GLuint CompileShader(GLenum type, const char* defines, const char* body)
{
	const char* sources[3] = { kShaderHeader, defines, body };

	GLuint shader = glCreateShader(type);
	glShaderSource(shader, 3, sources, NULL);
	glCompileShader(shader);

	GLint ok = 0;
	glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
	if (!ok)
	{
		char log[2048];
		glGetShaderInfoLog(shader, sizeof(log), NULL, log);
		SDL_Log("GLCompat: shader compile failed:\n%s\n--- defines ---\n%s", log, defines);
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Bugdom 2", "Shader compilation failed. See log for details.", NULL);
		exit(1);
	}
	return shader;
}

static GLuint LinkProgram(GLuint vs, GLuint fs, bool bindAllAttribs)
{
	GLuint prog = glCreateProgram();
	glAttachShader(prog, vs);
	glAttachShader(prog, fs);
	glBindAttribLocation(prog, ATTR_POSITION, "aPosition");
	if (bindAllAttribs)
	{
		glBindAttribLocation(prog, ATTR_NORMAL, "aNormal");
		glBindAttribLocation(prog, ATTR_COLOR, "aColor");
		glBindAttribLocation(prog, ATTR_TEXCOORD0, "aTexCoord0");
		glBindAttribLocation(prog, ATTR_TEXCOORD1, "aTexCoord1");
	}
	glLinkProgram(prog);

	GLint ok = 0;
	glGetProgramiv(prog, GL_LINK_STATUS, &ok);
	if (!ok)
	{
		char log[2048];
		glGetProgramInfoLog(prog, sizeof(log), NULL, log);
		SDL_Log("GLCompat: program link failed:\n%s", log);
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Bugdom 2", "Shader link failed. See log for details.", NULL);
		exit(1);
	}

	glDeleteShader(vs);
	glDeleteShader(fs);
	return prog;
}

static Program* CreateProgram(uint32_t key)
{
	if (gGLC.numPrograms >= kMaxPrograms)
	{
		// Extremely unlikely; recycle the cache.
		glUseProgram(0);
		for (int i = 0; i < gGLC.numPrograms; i++)
			glDeleteProgram(gGLC.programs[i].program);
		gGLC.numPrograms = 0;
	}

	char defines[512];
	int unitEnabled[kNumTexUnits];
	int env[kNumTexUnits], crgb[kNumTexUnits], calpha[kNumTexUnits], texgen[kNumTexUnits];
	for (int u = 0; u < kNumTexUnits; u++)
	{
		uint32_t uk = key >> KEY_UNIT_SHIFT(u);
		unitEnabled[u] = (uk & UNITKEY_ENABLED) ? 1 : 0;
		env[u] = (int)((uk >> UNITKEY_ENV_SHIFT) & 7);
		crgb[u] = (int)((uk >> UNITKEY_CRGB_SHIFT) & 3);
		calpha[u] = (int)((uk >> UNITKEY_CA_SHIFT) & 3);
		texgen[u] = (uk & UNITKEY_TEXGEN) ? 1 : 0;
	}

	SDL_snprintf(defines, sizeof(defines),
		"#define LIGHTING %d\n"
		"#define TWOSIDE %d\n"
		"#define COLORMAT %d\n"
		"#define FOGMODE %d\n"
		"#define ALPHAFUNC %d\n"
		"#define TEX0 %d\n#define ENV0 %d\n#define CRGB0 %d\n#define CALPHA0 %d\n#define TEXGEN0 %d\n"
		"#define TEX1 %d\n#define ENV1 %d\n#define CRGB1 %d\n#define CALPHA1 %d\n#define TEXGEN1 %d\n",
		(key & KEY_LIGHTING) ? 1 : 0,
		(key & KEY_TWOSIDE) ? 1 : 0,
		(int)((key >> KEY_COLORMAT_SHIFT) & 7),
		(int)((key >> KEY_FOG_SHIFT) & 3),
		(int)((key >> KEY_ALPHA_SHIFT) & 7),
		unitEnabled[0], env[0], crgb[0], calpha[0], texgen[0],
		unitEnabled[1], env[1], crgb[1], calpha[1], texgen[1]);

	GLuint vs = CompileShader(GL_VERTEX_SHADER, defines, kVertexShaderBody);
	GLuint fs = CompileShader(GL_FRAGMENT_SHADER, defines, kFragmentShaderBody);
	GLuint prog = LinkProgram(vs, fs, true);

	Program* p = &gGLC.programs[gGLC.numPrograms++];
	memset(p, 0, sizeof(*p));
	p->key = key;
	p->program = prog;

	p->uMVP				= glGetUniformLocation(prog, "uMVP");
	p->uModelView		= glGetUniformLocation(prog, "uModelView");
	p->uNormalMatrix	= glGetUniformLocation(prog, "uNormalMatrix");
	p->uTexMatrix[0]	= glGetUniformLocation(prog, "uTexMatrix0");
	p->uTexMatrix[1]	= glGetUniformLocation(prog, "uTexMatrix1");
	p->uNumLights		= glGetUniformLocation(prog, "uNumLights");
	p->uLightPos		= glGetUniformLocation(prog, "uLightPos");
	p->uLightAmbient	= glGetUniformLocation(prog, "uLightAmbient");
	p->uLightDiffuse	= glGetUniformLocation(prog, "uLightDiffuse");
	p->uSceneAmbient	= glGetUniformLocation(prog, "uSceneAmbient");
	p->uMatAmbient		= glGetUniformLocation(prog, "uMatAmbient");
	p->uMatDiffuse		= glGetUniformLocation(prog, "uMatDiffuse");
	p->uMatEmission		= glGetUniformLocation(prog, "uMatEmission");
	p->uFogColor		= glGetUniformLocation(prog, "uFogColor");
	p->uFogParams		= glGetUniformLocation(prog, "uFogParams");
	p->uAlphaRef		= glGetUniformLocation(prog, "uAlphaRef");
	p->uEnvColor[0]		= glGetUniformLocation(prog, "uEnvColor0");
	p->uEnvColor[1]		= glGetUniformLocation(prog, "uEnvColor1");

	glUseProgram(prog);
	GLint tex0 = glGetUniformLocation(prog, "uTexture0");
	GLint tex1 = glGetUniformLocation(prog, "uTexture1");
	if (tex0 >= 0) glUniform1i(tex0, 0);
	if (tex1 >= 0) glUniform1i(tex1, 1);
	gGLC.currentProgram = p;

	return p;
}

/****************************/
/*      STATE → KEY         */
/****************************/

static uint32_t EnvModeIndex(GLenum mode)
{
	switch (mode)
	{
		case GL_MODULATE:	return ENV_MODULATE;
		case GL_REPLACE:	return ENV_REPLACE;
		case GL_DECAL:		return ENV_DECAL;
		case GL_ADD:		return ENV_ADD;
		case GL_BLEND:		return ENV_BLEND;
		case GL_COMBINE:	return ENV_COMBINE;
		default:			return ENV_MODULATE;
	}
}

static uint32_t CombineIndex(GLenum op)
{
	switch (op)
	{
		case GL_REPLACE:	return COMBINE_REPLACE;
		case GL_MODULATE:	return COMBINE_MODULATE;
		case GL_ADD:		return COMBINE_ADD;
		case GL_ADD_SIGNED:	return COMBINE_ADD_SIGNED;
		default:			return COMBINE_MODULATE;
	}
}

static uint32_t AlphaFuncIndex(GLenum func)
{
	switch (func)
	{
		case GL_NEVER:		return 1;
		case GL_LESS:		return 2;
		case GL_EQUAL:		return 3;
		case GL_LEQUAL:		return 4;
		case GL_GREATER:	return 5;
		case GL_NOTEQUAL:	return 6;
		case GL_GEQUAL:		return 7;
		case GL_ALWAYS:
		default:			return 0;
	}
}

static uint32_t ColorMaterialIndex(void)
{
	if (!gGLC.colorMaterial)
		return COLORMAT_OFF;
	switch (gGLC.colorMaterialMode)
	{
		case GL_AMBIENT_AND_DIFFUSE:	return COLORMAT_AMBIENT_AND_DIFFUSE;
		case GL_DIFFUSE:				return COLORMAT_DIFFUSE;
		case GL_AMBIENT:				return COLORMAT_AMBIENT;
		case GL_EMISSION:				return COLORMAT_EMISSION;
		default:						return COLORMAT_OFF;
	}
}

static uint32_t ComputeKey(void)
{
	uint32_t key = 0;

	if (gGLC.lighting)
	{
		key |= KEY_LIGHTING;
		if (gGLC.twoSide)
			key |= KEY_TWOSIDE;
		key |= ColorMaterialIndex() << KEY_COLORMAT_SHIFT;
	}

	if (gGLC.fog)
	{
		uint32_t fogMode = FOGMODE_EXP;
		if (gGLC.fogMode == GL_LINEAR) fogMode = FOGMODE_LINEAR;
		else if (gGLC.fogMode == GL_EXP2) fogMode = FOGMODE_EXP2;
		key |= fogMode << KEY_FOG_SHIFT;
	}

	if (gGLC.alphaTest)
		key |= AlphaFuncIndex(gGLC.alphaFunc) << KEY_ALPHA_SHIFT;

	for (int u = 0; u < kNumTexUnits; u++)
	{
		const TexUnit* tu = &gGLC.units[u];
		if (!tu->texture2D)
			continue;

		uint32_t uk = UNITKEY_ENABLED;
		uk |= EnvModeIndex(tu->envMode) << UNITKEY_ENV_SHIFT;
		if (tu->envMode == GL_COMBINE)
		{
			uk |= CombineIndex(tu->combineRGB) << UNITKEY_CRGB_SHIFT;
			uk |= CombineIndex(tu->combineAlpha) << UNITKEY_CA_SHIFT;
		}
		if (tu->texGenS && tu->texGenT
			&& tu->texGenModeS == GL_SPHERE_MAP && tu->texGenModeT == GL_SPHERE_MAP)
		{
			uk |= UNITKEY_TEXGEN;
		}
		key |= uk << KEY_UNIT_SHIFT(u);
	}

	return key;
}

static Program* GetProgram(uint32_t key)
{
	Program* cur = gGLC.currentProgram;
	if (cur && cur->key == key)
		return cur;

	for (int i = 0; i < gGLC.numPrograms; i++)
	{
		if (gGLC.programs[i].key == key)
		{
			Program* p = &gGLC.programs[i];
			glUseProgram(p->program);
			gGLC.currentProgram = p;
			return p;
		}
	}

	return CreateProgram(key);		// binds it
}

/****************************/
/*     UNIFORM UPLOAD       */
/****************************/

static void UpdateDerivedMatrices(void)
{
	if (gGLC.derivedGen == gGLC.mvGen)
		return;

	const Mat4* mv = &gGLC.stacks[MATRIX_MODELVIEW][gGLC.stackTop[MATRIX_MODELVIEW]];
	const Mat4* p = &gGLC.stacks[MATRIX_PROJECTION][gGLC.stackTop[MATRIX_PROJECTION]];
	Mat4_Mul(&gGLC.mvp, p, mv);
	Mat4_NormalMatrix(mv, gGLC.normalMatrix);
	gGLC.derivedGen = gGLC.mvGen;
}

static void UploadUniforms(Program* p)
{
	if (p->gen[GROUP_TRANSFORM] != gGLC.mvGen)
	{
		UpdateDerivedMatrices();
		const Mat4* mv = &gGLC.stacks[MATRIX_MODELVIEW][gGLC.stackTop[MATRIX_MODELVIEW]];
		glUniformMatrix4fv(p->uMVP, 1, GL_FALSE, gGLC.mvp.m);
		if (p->uModelView >= 0)		glUniformMatrix4fv(p->uModelView, 1, GL_FALSE, mv->m);
		if (p->uNormalMatrix >= 0)	glUniformMatrix3fv(p->uNormalMatrix, 1, GL_FALSE, gGLC.normalMatrix);
		p->gen[GROUP_TRANSFORM] = gGLC.mvGen;
	}

	if (p->gen[GROUP_TEXMATRIX] != gGLC.texMatGen)
	{
		for (int u = 0; u < kNumTexUnits; u++)
		{
			if (p->uTexMatrix[u] >= 0)
			{
				int s = MATRIX_TEXTURE0 + u;
				glUniformMatrix4fv(p->uTexMatrix[u], 1, GL_FALSE, gGLC.stacks[s][gGLC.stackTop[s]].m);
			}
		}
		p->gen[GROUP_TEXMATRIX] = gGLC.texMatGen;
	}

	if (p->uNumLights >= 0 && p->gen[GROUP_LIGHTS] != gGLC.groupGen[GROUP_LIGHTS])
	{
		float pos[kMaxShaderLights * 4];
		float amb[kMaxShaderLights * 4];
		float dif[kMaxShaderLights * 4];
		int n = 0;
		for (int i = 0; i < kMaxLights && n < kMaxShaderLights; i++)
		{
			const Light* l = &gGLC.lights[i];
			if (!l->enabled)
				continue;
			memcpy(&pos[n*4], l->position, sizeof(float)*4);
			memcpy(&amb[n*4], l->ambient, sizeof(float)*4);
			memcpy(&dif[n*4], l->diffuse, sizeof(float)*4);
			n++;
		}
		for (int i = n; i < kMaxShaderLights; i++)
		{
			Vec4Set(&pos[i*4], 0, 0, 1, 0);
			Vec4Set(&amb[i*4], 0, 0, 0, 0);
			Vec4Set(&dif[i*4], 0, 0, 0, 0);
		}
		glUniform1i(p->uNumLights, n);
		glUniform4fv(p->uLightPos, kMaxShaderLights, pos);
		glUniform4fv(p->uLightAmbient, kMaxShaderLights, amb);
		glUniform4fv(p->uLightDiffuse, kMaxShaderLights, dif);
		glUniform4fv(p->uSceneAmbient, 1, gGLC.sceneAmbient);
		p->gen[GROUP_LIGHTS] = gGLC.groupGen[GROUP_LIGHTS];
	}

	if (p->uMatAmbient >= 0 && p->gen[GROUP_MATERIAL] != gGLC.groupGen[GROUP_MATERIAL])
	{
		glUniform4fv(p->uMatAmbient, 1, gGLC.matAmbient);
		glUniform4fv(p->uMatDiffuse, 1, gGLC.matDiffuse);
		glUniform4fv(p->uMatEmission, 1, gGLC.matEmission);
		p->gen[GROUP_MATERIAL] = gGLC.groupGen[GROUP_MATERIAL];
	}

	if (p->uFogColor >= 0 && p->gen[GROUP_FOG] != gGLC.groupGen[GROUP_FOG])
	{
		float range = gGLC.fogEnd - gGLC.fogStart;
		float params[4] =
		{
			gGLC.fogStart,
			gGLC.fogEnd,
			gGLC.fogDensity,
			(fabsf(range) > 1e-6f) ? (1.0f / range) : 0.0f,
		};
		glUniform4fv(p->uFogColor, 1, gGLC.fogColor);
		glUniform4fv(p->uFogParams, 1, params);
		p->gen[GROUP_FOG] = gGLC.groupGen[GROUP_FOG];
	}

	if (p->uAlphaRef >= 0 && p->gen[GROUP_ALPHA] != gGLC.groupGen[GROUP_ALPHA])
	{
		float ref = gGLC.alphaRef;
		if (ref < 0) ref = 0;
		if (ref > 1) ref = 1;
		glUniform1f(p->uAlphaRef, ref);
		p->gen[GROUP_ALPHA] = gGLC.groupGen[GROUP_ALPHA];
	}

	if (p->gen[GROUP_TEXENV] != gGLC.groupGen[GROUP_TEXENV])
	{
		for (int u = 0; u < kNumTexUnits; u++)
		{
			if (p->uEnvColor[u] >= 0)
				glUniform4fv(p->uEnvColor[u], 1, gGLC.units[u].envColor);
		}
		p->gen[GROUP_TEXENV] = gGLC.groupGen[GROUP_TEXENV];
	}
}

/****************************/
/*   STREAMING BUFFERS      */
/****************************/

static void BindArrayBuffer(GLuint buffer)
{
	if (gGLC.boundArrayBuffer != buffer)
	{
		glBindBuffer(GL_ARRAY_BUFFER, buffer);
		gGLC.boundArrayBuffer = buffer;
	}
}

// Reserve 'bytes' in the stream VBO so that a whole draw's vertex data
// lands in one contiguous run without wrapping.
static void StreamVBOReserve(size_t bytes)
{
	BindArrayBuffer(gGLC.streamVBO);
	size_t aligned = (gGLC.streamVBOOffset + 15u) & ~(size_t)15u;
	if (aligned + bytes > kStreamVBOSize)
	{
		glBufferData(GL_ARRAY_BUFFER, kStreamVBOSize, NULL, GL_STREAM_DRAW);	// orphan
		gGLC.streamVBOOffset = 0;
	}
}

static size_t StreamVBOUpload(const void* data, size_t bytes)
{
	BindArrayBuffer(gGLC.streamVBO);
	size_t aligned = (gGLC.streamVBOOffset + 15u) & ~(size_t)15u;
	if (aligned + bytes > kStreamVBOSize)
	{
		glBufferData(GL_ARRAY_BUFFER, kStreamVBOSize, NULL, GL_STREAM_DRAW);
		aligned = 0;
	}
	glBufferSubData(GL_ARRAY_BUFFER, (GLintptr) aligned, (GLsizeiptr) bytes, data);
	gGLC.streamVBOOffset = aligned + bytes;
	return aligned;
}

static size_t StreamIBOUpload(const void* data, size_t bytes)
{
	size_t aligned = (gGLC.streamIBOOffset + 15u) & ~(size_t)15u;
	if (aligned + bytes > kStreamIBOSize)
	{
		glBufferData(GL_ELEMENT_ARRAY_BUFFER, kStreamIBOSize, NULL, GL_STREAM_DRAW);
		aligned = 0;
	}
	glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, (GLintptr) aligned, (GLsizeiptr) bytes, data);
	gGLC.streamIBOOffset = aligned + bytes;
	return aligned;
}

static void SetAttribArrayEnabled(int attr, bool enabled)
{
	if (gGLC.attribArrayEnabled[attr] == enabled)
		return;
	if (enabled)
		glEnableVertexAttribArray(attr);
	else
		glDisableVertexAttribArray(attr);
	gGLC.attribArrayEnabled[attr] = enabled;
}

static void SetCurrentAttribs(void)
{
	// Generic attribute "current values" stand in for disabled arrays,
	// exactly like the fixed-function current color/normal/texcoord.
	if (!gGLC.attribArrayEnabled[ATTR_NORMAL])
		glVertexAttrib4f(ATTR_NORMAL, gGLC.currentNormal[0], gGLC.currentNormal[1], gGLC.currentNormal[2], 0);
	if (!gGLC.attribArrayEnabled[ATTR_COLOR])
		glVertexAttrib4f(ATTR_COLOR, gGLC.currentColor[0], gGLC.currentColor[1], gGLC.currentColor[2], gGLC.currentColor[3]);
	for (int u = 0; u < kNumTexUnits; u++)
	{
		if (!gGLC.attribArrayEnabled[ATTR_TEXCOORD0 + u])
		{
			const float* t = gGLC.units[u].currentTexCoord;
			glVertexAttrib4f(ATTR_TEXCOORD0 + u, t[0], t[1], t[2], t[3]);
		}
	}
}

static void PrepareDraw(void)
{
	Program* p = GetProgram(ComputeKey());
	UploadUniforms(p);
}

/****************************/
/*       INIT / SHUTDOWN    */
/****************************/

static const char* kProbeVS =
	"in vec4 aPosition;\n"
	"uniform vec4 uRect;\n"		// x0, y0, x1, y1 in NDC; z in aPosition.z
	"void main()\n"
	"{\n"
	"	gl_Position = vec4(mix(uRect.x, uRect.z, aPosition.x), mix(uRect.y, uRect.w, aPosition.y), aPosition.z, 1.0);\n"
	"}\n";

static const char* kProbeFS =
	"out vec4 fragColor;\n"
	"void main() { fragColor = vec4(1.0); }\n";

void GLC_Init(void)
{
#if B2_GL_LOADER
	GLC_LoadFunctions();
#endif

	memset(&gGLC, 0, sizeof(gGLC));
	ResetState();

	glGenVertexArrays(1, &gGLC.vao);
	glBindVertexArray(gGLC.vao);

	glGenBuffers(1, &gGLC.streamVBO);
	glBindBuffer(GL_ARRAY_BUFFER, gGLC.streamVBO);
	glBufferData(GL_ARRAY_BUFFER, kStreamVBOSize, NULL, GL_STREAM_DRAW);
	gGLC.boundArrayBuffer = gGLC.streamVBO;

	glGenBuffers(1, &gGLC.streamIBO);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gGLC.streamIBO);		// VAO state; stays bound
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, kStreamIBOSize, NULL, GL_STREAM_DRAW);

	// Converted texture data is always tightly packed
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

	GLfloat lineRange[2] = {1, 1};
	glGetFloatv(GL_ALIASED_LINE_WIDTH_RANGE, lineRange);
	while (glGetError() != GL_NO_ERROR) {}
	gGLC.lineWidthRange[0] = lineRange[0];
	gGLC.lineWidthRange[1] = lineRange[1];

			/* DEPTH PROBE PROGRAM */

	GLuint vs = CompileShader(GL_VERTEX_SHADER, "", kProbeVS);
	GLuint fs = CompileShader(GL_FRAGMENT_SHADER, "", kProbeFS);
	gGLC.probeProgram = LinkProgram(vs, fs, false);
	gGLC.probeUPos = glGetUniformLocation(gGLC.probeProgram, "uRect");
	glGenQueries(2, gGLC.probeQueries);

	gGLC.initialized = true;

	SDL_Log("GLCompat: %s / %s / %s", GLC_GetBackendName(),
		(const char*) glGetString(GL_VERSION), (const char*) glGetString(GL_RENDERER));
}

void GLC_Shutdown(void)
{
	if (!gGLC.initialized)
		return;

	glUseProgram(0);
	for (int i = 0; i < gGLC.numPrograms; i++)
		glDeleteProgram(gGLC.programs[i].program);
	gGLC.numPrograms = 0;
	gGLC.currentProgram = NULL;

	if (gGLC.probeProgram)
		glDeleteProgram(gGLC.probeProgram);
	glDeleteQueries(2, gGLC.probeQueries);

	glDeleteBuffers(1, &gGLC.streamVBO);
	glDeleteBuffers(1, &gGLC.streamIBO);
	glDeleteVertexArrays(1, &gGLC.vao);

	SDL_free(gGLC.immVerts);
	SDL_free(gGLC.immScratch);
	SDL_free(gGLC.convBuffer);
	memset(&gGLC, 0, sizeof(gGLC));
}

const char* GLC_GetBackendName(void)
{
#if B2_GLES && defined(B2_IOS_ANGLE)
	return "OpenGL ES 3.0 (ANGLE)";
#elif B2_GLES
	return "OpenGL ES 3.0";
#elif defined(__APPLE__)
	return "OpenGL 4.1 core";
#else
	return "OpenGL 3.3 core";
#endif
}

/****************************/
/*      CAPABILITIES        */
/****************************/

static bool* LegacyCap(GLenum cap, int* outGroup)
{
	*outGroup = -1;
	switch (cap)
	{
		case GL_LIGHTING:			return &gGLC.lighting;
		case GL_COLOR_MATERIAL:		return &gGLC.colorMaterial;
		case GL_NORMALIZE:			return &gGLC.normalize;
		case GL_RESCALE_NORMAL:		return &gGLC.rescaleNormal;
		case GL_FOG:				return &gGLC.fog;
		case GL_ALPHA_TEST:			return &gGLC.alphaTest;
		case GL_TEXTURE_2D:			return &gGLC.units[gGLC.activeUnit].texture2D;
		case GL_TEXTURE_GEN_S:		return &gGLC.units[gGLC.activeUnit].texGenS;
		case GL_TEXTURE_GEN_T:		return &gGLC.units[gGLC.activeUnit].texGenT;
		default:
			if (cap >= GL_LIGHT0 && cap < GL_LIGHT0 + kMaxLights)
			{
				*outGroup = GROUP_LIGHTS;
				return &gGLC.lights[cap - GL_LIGHT0].enabled;
			}
			return NULL;
	}
}

static void SetCap(GLenum cap, bool enable)
{
	int group;
	bool* flag = LegacyCap(cap, &group);
	if (flag)
	{
		*flag = enable;
		if (group >= 0)
			BumpGroup(group);
		return;
	}

	switch (cap)
	{
		case GL_TEXTURE_GEN_R:
		case GL_TEXTURE_GEN_Q:
			return;

		case GL_BLEND:			gGLC.blend = enable; break;
		case GL_CULL_FACE:		gGLC.cullFace = enable; break;
		case GL_DEPTH_TEST:		gGLC.depthTest = enable; break;
		default:				break;
	}

	if (enable)
		glEnable(cap);
	else
		glDisable(cap);
}

void GLC_Enable(GLenum cap)		{ SetCap(cap, true); }
void GLC_Disable(GLenum cap)	{ SetCap(cap, false); }

GLboolean GLC_IsEnabled(GLenum cap)
{
	int group;
	bool* flag = LegacyCap(cap, &group);
	if (flag)
		return *flag ? GL_TRUE : GL_FALSE;

	switch (cap)
	{
		case GL_BLEND:			return gGLC.blend ? GL_TRUE : GL_FALSE;
		case GL_CULL_FACE:		return gGLC.cullFace ? GL_TRUE : GL_FALSE;
		case GL_DEPTH_TEST:		return gGLC.depthTest ? GL_TRUE : GL_FALSE;
		default:				return glIsEnabled(cap);
	}
}

/****************************/
/*         QUERIES          */
/****************************/

void GLC_GetFloatv(GLenum pname, GLfloat* params)
{
	switch (pname)
	{
		case GL_MODELVIEW_MATRIX:
			memcpy(params, gGLC.stacks[MATRIX_MODELVIEW][gGLC.stackTop[MATRIX_MODELVIEW]].m, sizeof(float)*16);
			return;
		case GL_PROJECTION_MATRIX:
			memcpy(params, gGLC.stacks[MATRIX_PROJECTION][gGLC.stackTop[MATRIX_PROJECTION]].m, sizeof(float)*16);
			return;
		case GL_TEXTURE_MATRIX:
		{
			int s = MATRIX_TEXTURE0 + gGLC.activeUnit;
			memcpy(params, gGLC.stacks[s][gGLC.stackTop[s]].m, sizeof(float)*16);
			return;
		}
		case GL_CURRENT_COLOR:
			memcpy(params, gGLC.currentColor, sizeof(float)*4);
			return;
		case GL_CURRENT_NORMAL:
			memcpy(params, gGLC.currentNormal, sizeof(float)*3);
			return;
		case GL_FOG_START:		params[0] = gGLC.fogStart; return;
		case GL_FOG_END:		params[0] = gGLC.fogEnd; return;
		case GL_FOG_DENSITY:	params[0] = gGLC.fogDensity; return;
		case GL_FOG_COLOR:		memcpy(params, gGLC.fogColor, sizeof(float)*4); return;
		case GL_ALPHA_TEST_REF:	params[0] = gGLC.alphaRef; return;
		case GL_LIGHT_MODEL_AMBIENT: memcpy(params, gGLC.sceneAmbient, sizeof(float)*4); return;
		default:
			glGetFloatv(pname, params);
			return;
	}
}

void GLC_GetIntegerv(GLenum pname, GLint* params)
{
	switch (pname)
	{
		case GL_BLEND_SRC:			params[0] = (GLint) gGLC.blendSrc; return;
		case GL_BLEND_DST:			params[0] = (GLint) gGLC.blendDst; return;
		case GL_ALPHA_TEST_FUNC:	params[0] = (GLint) gGLC.alphaFunc; return;
		case GL_FOG_MODE:			params[0] = (GLint) gGLC.fogMode; return;
		case GL_UNPACK_ALIGNMENT:	params[0] = gGLC.unpackAlignment; return;
		case GL_UNPACK_ROW_LENGTH:	params[0] = gGLC.unpackRowLength; return;
		case GL_DEPTH_WRITEMASK:	params[0] = gGLC.depthWriteMask; return;
		default:
			glGetIntegerv(pname, params);
			return;
	}
}

void GLC_GetBooleanv(GLenum pname, GLboolean* params)
{
	switch (pname)
	{
		case GL_DEPTH_WRITEMASK:	params[0] = gGLC.depthWriteMask; return;
		case GL_COLOR_WRITEMASK:	memcpy(params, gGLC.colorMask, sizeof(gGLC.colorMask)); return;
		default:
		{
			if (pname == GL_LIGHTING || pname == GL_FOG || pname == GL_ALPHA_TEST
				|| pname == GL_TEXTURE_2D || pname == GL_COLOR_MATERIAL || pname == GL_NORMALIZE)
			{
				params[0] = GLC_IsEnabled(pname);
				return;
			}
			glGetBooleanv(pname, params);
			return;
		}
	}
}

/****************************/
/*    MISC STATE            */
/****************************/

void GLC_Hint(GLenum target, GLenum mode)
{
	switch (target)
	{
		case GL_FOG_HINT:
		case GL_PERSPECTIVE_CORRECTION_HINT:
		case 0x0C51:	// GL_POINT_SMOOTH_HINT
		case 0x0C52:	// GL_LINE_SMOOTH_HINT
		case 0x0C53:	// GL_POLYGON_SMOOTH_HINT
			return;
		default:
			glHint(target, mode);
	}
}

void GLC_ShadeModel(GLenum mode)
{
	(void) mode;		// smooth shading only
}

void GLC_BlendFunc(GLenum sfactor, GLenum dfactor)
{
	gGLC.blendSrc = sfactor;
	gGLC.blendDst = dfactor;
	glBlendFunc(sfactor, dfactor);
}

void GLC_DepthMask(GLboolean flag)
{
	gGLC.depthWriteMask = flag ? GL_TRUE : GL_FALSE;
	glDepthMask(flag);
}

void GLC_ColorMask(GLboolean r, GLboolean g, GLboolean b, GLboolean a)
{
	gGLC.colorMask[0] = r;
	gGLC.colorMask[1] = g;
	gGLC.colorMask[2] = b;
	gGLC.colorMask[3] = a;
	glColorMask(r, g, b, a);
}

void GLC_PolygonMode(GLenum face, GLenum mode)
{
#if B2_GLES
	(void) face;
	(void) mode;		// wireframe debug view unavailable on GLES
#else
	glPolygonMode(GL_FRONT_AND_BACK, mode);
	(void) face;
#endif
}

void GLC_LineWidth(GLfloat width)
{
	if (width < gGLC.lineWidthRange[0]) width = gGLC.lineWidthRange[0];
	if (width > gGLC.lineWidthRange[1]) width = gGLC.lineWidthRange[1];
	if (width < 1) width = 1;
	glLineWidth(width);
}

void GLC_PixelStorei(GLenum pname, GLint param)
{
	switch (pname)
	{
		case GL_UNPACK_ALIGNMENT:	gGLC.unpackAlignment = param; return;		// applied during conversion
		case GL_UNPACK_ROW_LENGTH:	gGLC.unpackRowLength = param; return;
		default:					glPixelStorei(pname, param); return;
	}
}

void GLC_ActiveTexture(GLenum texture)
{
	int unit = (int) (texture - GL_TEXTURE0);
	if (unit < 0 || unit >= kNumTexUnits)
		unit = 0;
	gGLC.activeUnit = unit;
	glActiveTexture(GL_TEXTURE0 + unit);
}

void GLC_ClientActiveTexture(GLenum texture)
{
	int unit = (int) (texture - GL_TEXTURE0);
	if (unit < 0 || unit >= kNumTexUnits)
		unit = 0;
	gGLC.clientActiveUnit = unit;
}

/****************************/
/*      MATRIX STACKS       */
/****************************/

void GLC_MatrixMode(GLenum mode)
{
	switch (mode)
	{
		case GL_MODELVIEW:	gGLC.matrixMode = MATRIX_MODELVIEW; break;
		case GL_PROJECTION:	gGLC.matrixMode = MATRIX_PROJECTION; break;
		case GL_TEXTURE:	gGLC.matrixMode = MATRIX_TEXTURE0 + gGLC.activeUnit; break;
		default:			break;
	}
}

void GLC_LoadIdentity(void)
{
	Mat4_Identity(CurrentMatrix());
	MatrixChanged(gGLC.matrixMode);
}

void GLC_LoadMatrixf(const GLfloat* m)
{
	memcpy(CurrentMatrix()->m, m, sizeof(float)*16);
	MatrixChanged(gGLC.matrixMode);
}

void GLC_MultMatrixf(const GLfloat* m)
{
	Mat4 rhs;
	memcpy(rhs.m, m, sizeof(float)*16);
	MultCurrent(&rhs);
}

void GLC_PushMatrix(void)
{
	int s = gGLC.matrixMode;
	if (gGLC.stackTop[s] + 1 >= kMatrixStackDepth)
	{
		SDL_Log("GLCompat: matrix stack overflow (stack %d)", s);
		return;
	}
	gGLC.stacks[s][gGLC.stackTop[s] + 1] = gGLC.stacks[s][gGLC.stackTop[s]];
	gGLC.stackTop[s]++;
}

void GLC_PopMatrix(void)
{
	int s = gGLC.matrixMode;
	if (gGLC.stackTop[s] <= 0)
	{
		SDL_Log("GLCompat: matrix stack underflow (stack %d)", s);
		return;
	}
	gGLC.stackTop[s]--;
	MatrixChanged(s);
}

void GLC_Translatef(GLfloat x, GLfloat y, GLfloat z)
{
	Mat4 t;
	Mat4_Identity(&t);
	t.m[12] = x;
	t.m[13] = y;
	t.m[14] = z;
	MultCurrent(&t);
}

void GLC_Rotatef(GLfloat angleDegrees, GLfloat x, GLfloat y, GLfloat z)
{
	float len = sqrtf(x*x + y*y + z*z);
	if (len <= 0)
		return;
	x /= len; y /= len; z /= len;

	float a = angleDegrees * (float)(GLC_PI / 180.0);
	float c = cosf(a);
	float s = sinf(a);
	float t = 1 - c;

	Mat4 r;
	Mat4_Identity(&r);
	r.m[0] = x*x*t + c;		r.m[4] = x*y*t - z*s;	r.m[8]  = x*z*t + y*s;
	r.m[1] = y*x*t + z*s;	r.m[5] = y*y*t + c;		r.m[9]  = y*z*t - x*s;
	r.m[2] = x*z*t - y*s;	r.m[6] = y*z*t + x*s;	r.m[10] = z*z*t + c;
	MultCurrent(&r);
}

void GLC_Scalef(GLfloat x, GLfloat y, GLfloat z)
{
	Mat4 sc;
	Mat4_Identity(&sc);
	sc.m[0] = x;
	sc.m[5] = y;
	sc.m[10] = z;
	MultCurrent(&sc);
}

void GLC_Ortho(GLdouble l, GLdouble r, GLdouble b, GLdouble t, GLdouble n, GLdouble f)
{
	Mat4 o;
	Mat4_Identity(&o);
	o.m[0] = (float)(2.0 / (r - l));
	o.m[5] = (float)(2.0 / (t - b));
	o.m[10] = (float)(-2.0 / (f - n));
	o.m[12] = (float)(-(r + l) / (r - l));
	o.m[13] = (float)(-(t + b) / (t - b));
	o.m[14] = (float)(-(f + n) / (f - n));
	MultCurrent(&o);
}

void GLC_Frustum(GLdouble l, GLdouble r, GLdouble b, GLdouble t, GLdouble n, GLdouble f)
{
	Mat4 m;
	memset(&m, 0, sizeof(m));
	m.m[0] = (float)(2.0 * n / (r - l));
	m.m[5] = (float)(2.0 * n / (t - b));
	m.m[8] = (float)((r + l) / (r - l));
	m.m[9] = (float)((t + b) / (t - b));
	m.m[10] = (float)(-(f + n) / (f - n));
	m.m[11] = -1;
	m.m[14] = (float)(-2.0 * f * n / (f - n));
	MultCurrent(&m);
}

/****************************/
/*   LIGHTING & MATERIALS   */
/****************************/

void GLC_Lightfv(GLenum light, GLenum pname, const GLfloat* params)
{
	int i = (int) (light - GL_LIGHT0);
	if (i < 0 || i >= kMaxLights)
		return;
	Light* l = &gGLC.lights[i];

	switch (pname)
	{
		case GL_POSITION:
		{
			const Mat4* mv = &gGLC.stacks[MATRIX_MODELVIEW][gGLC.stackTop[MATRIX_MODELVIEW]];
			Mat4_TransformVec4(mv, params, l->position);
			if (l->position[3] == 0)
			{
				float len = sqrtf(l->position[0]*l->position[0] + l->position[1]*l->position[1] + l->position[2]*l->position[2]);
				if (len > 0)
				{
					l->position[0] /= len;
					l->position[1] /= len;
					l->position[2] /= len;
				}
			}
			break;
		}
		case GL_AMBIENT:	memcpy(l->ambient, params, sizeof(float)*4); break;
		case GL_DIFFUSE:	memcpy(l->diffuse, params, sizeof(float)*4); break;
		case GL_SPECULAR:	memcpy(l->specular, params, sizeof(float)*4); break;
		default:			return;		// spotlights/attenuation unused by the game
	}
	BumpGroup(GROUP_LIGHTS);
}

void GLC_Lightf(GLenum light, GLenum pname, GLfloat param)
{
	(void) light;
	(void) pname;
	(void) param;
}

void GLC_LightModelfv(GLenum pname, const GLfloat* params)
{
	switch (pname)
	{
		case GL_LIGHT_MODEL_AMBIENT:
			memcpy(gGLC.sceneAmbient, params, sizeof(float)*4);
			BumpGroup(GROUP_LIGHTS);
			break;
		case GL_LIGHT_MODEL_TWO_SIDE:
			gGLC.twoSide = params[0] != 0;
			break;
		default:
			break;
	}
}

void GLC_LightModeli(GLenum pname, GLint param)
{
	if (pname == GL_LIGHT_MODEL_TWO_SIDE)
		gGLC.twoSide = param != 0;
}

void GLC_Materialfv(GLenum face, GLenum pname, const GLfloat* params)
{
	(void) face;		// front and back share one material
	switch (pname)
	{
		case GL_AMBIENT:				memcpy(gGLC.matAmbient, params, sizeof(float)*4); break;
		case GL_DIFFUSE:				memcpy(gGLC.matDiffuse, params, sizeof(float)*4); break;
		case GL_AMBIENT_AND_DIFFUSE:
			memcpy(gGLC.matAmbient, params, sizeof(float)*4);
			memcpy(gGLC.matDiffuse, params, sizeof(float)*4);
			break;
		case GL_SPECULAR:				memcpy(gGLC.matSpecular, params, sizeof(float)*4); break;
		case GL_EMISSION:				memcpy(gGLC.matEmission, params, sizeof(float)*4); break;
		case GL_SHININESS:				gGLC.matShininess = params[0]; break;
		default:						return;
	}
	BumpGroup(GROUP_MATERIAL);
}

void GLC_Materialf(GLenum face, GLenum pname, GLfloat param)
{
	(void) face;
	if (pname == GL_SHININESS)
	{
		gGLC.matShininess = param;
		BumpGroup(GROUP_MATERIAL);
	}
}

void GLC_ColorMaterial(GLenum face, GLenum mode)
{
	(void) face;
	gGLC.colorMaterialMode = mode;
}

// With GL_COLOR_MATERIAL enabled, glColor also writes into the tracked material
// so that the material stays correct if color material is later disabled.
static bool CopyColorIfChanged(float* dst)
{
	if (memcmp(dst, gGLC.currentColor, sizeof(float)*4) == 0)
		return false;
	memcpy(dst, gGLC.currentColor, sizeof(float)*4);
	return true;
}

static void ApplyColorToMaterial(void)
{
	if (!gGLC.colorMaterial)
		return;
	bool changed = false;
	switch (gGLC.colorMaterialMode)
	{
		case GL_AMBIENT_AND_DIFFUSE:
			changed |= CopyColorIfChanged(gGLC.matAmbient);
			changed |= CopyColorIfChanged(gGLC.matDiffuse);
			break;
		case GL_AMBIENT:	changed = CopyColorIfChanged(gGLC.matAmbient); break;
		case GL_DIFFUSE:	changed = CopyColorIfChanged(gGLC.matDiffuse); break;
		case GL_EMISSION:	changed = CopyColorIfChanged(gGLC.matEmission); break;
		default:			return;
	}
	if (changed)
		BumpGroup(GROUP_MATERIAL);
}

/****************************/
/*           FOG            */
/****************************/

void GLC_Fogf(GLenum pname, GLfloat param)
{
	switch (pname)
	{
		case GL_FOG_START:		gGLC.fogStart = param; break;
		case GL_FOG_END:		gGLC.fogEnd = param; break;
		case GL_FOG_DENSITY:	gGLC.fogDensity = param; break;
		case GL_FOG_MODE:		gGLC.fogMode = (GLenum) param; break;
		default:				return;
	}
	BumpGroup(GROUP_FOG);
}

void GLC_Fogi(GLenum pname, GLint param)
{
	if (pname == GL_FOG_MODE)
	{
		gGLC.fogMode = (GLenum) param;
		BumpGroup(GROUP_FOG);
	}
	else
	{
		GLC_Fogf(pname, (GLfloat) param);
	}
}

void GLC_Fogfv(GLenum pname, const GLfloat* params)
{
	if (pname == GL_FOG_COLOR)
	{
		memcpy(gGLC.fogColor, params, sizeof(float)*4);
		BumpGroup(GROUP_FOG);
	}
	else
	{
		GLC_Fogf(pname, params[0]);
	}
}

/****************************/
/*   TEXTURE ENVIRONMENT    */
/****************************/

void GLC_TexEnvi(GLenum target, GLenum pname, GLint param)
{
	if (target != GL_TEXTURE_ENV)
		return;
	TexUnit* tu = &gGLC.units[gGLC.activeUnit];
	switch (pname)
	{
		case GL_TEXTURE_ENV_MODE:	tu->envMode = (GLenum) param; break;
		case GL_COMBINE_RGB:		tu->combineRGB = (GLenum) param; break;
		case GL_COMBINE_ALPHA:		tu->combineAlpha = (GLenum) param; break;
		default:					break;		// sources/operands: defaults only
	}
}

void GLC_TexEnvf(GLenum target, GLenum pname, GLfloat param)
{
	GLC_TexEnvi(target, pname, (GLint) param);
}

void GLC_TexEnvfv(GLenum target, GLenum pname, const GLfloat* params)
{
	if (target == GL_TEXTURE_ENV && pname == GL_TEXTURE_ENV_COLOR)
	{
		memcpy(gGLC.units[gGLC.activeUnit].envColor, params, sizeof(float)*4);
		BumpGroup(GROUP_TEXENV);
	}
	else
	{
		GLC_TexEnvi(target, pname, (GLint) params[0]);
	}
}

void GLC_TexGeni(GLenum coord, GLenum pname, GLint param)
{
	if (pname != GL_TEXTURE_GEN_MODE)
		return;
	TexUnit* tu = &gGLC.units[gGLC.activeUnit];
	if (coord == GL_S)
		tu->texGenModeS = (GLenum) param;
	else if (coord == GL_T)
		tu->texGenModeT = (GLenum) param;
}

void GLC_AlphaFunc(GLenum func, GLfloat ref)
{
	gGLC.alphaFunc = func;
	if (gGLC.alphaRef != ref)
	{
		gGLC.alphaRef = ref;
		BumpGroup(GROUP_ALPHA);
	}
}

/****************************/
/*   CURRENT ATTRIBUTES     */
/****************************/

void GLC_Color4f(GLfloat r, GLfloat g, GLfloat b, GLfloat a)
{
	gGLC.currentColor[0] = r;
	gGLC.currentColor[1] = g;
	gGLC.currentColor[2] = b;
	gGLC.currentColor[3] = a;
	if (!gGLC.inBeginEnd)
		ApplyColorToMaterial();
}

void GLC_Color3f(GLfloat r, GLfloat g, GLfloat b)	{ GLC_Color4f(r, g, b, 1); }
void GLC_Color3fv(const GLfloat* v)					{ GLC_Color4f(v[0], v[1], v[2], 1); }
void GLC_Color4fv(const GLfloat* v)					{ GLC_Color4f(v[0], v[1], v[2], v[3]); }
void GLC_Color4ub(GLubyte r, GLubyte g, GLubyte b, GLubyte a)
{
	GLC_Color4f(r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f);
}

void GLC_Normal3f(GLfloat x, GLfloat y, GLfloat z)
{
	gGLC.currentNormal[0] = x;
	gGLC.currentNormal[1] = y;
	gGLC.currentNormal[2] = z;
}

void GLC_Normal3fv(const GLfloat* v)				{ GLC_Normal3f(v[0], v[1], v[2]); }

void GLC_TexCoord2f(GLfloat s, GLfloat t)
{
	float* tc = gGLC.units[0].currentTexCoord;
	tc[0] = s; tc[1] = t; tc[2] = 0; tc[3] = 1;
}

void GLC_TexCoord2fv(const GLfloat* v)				{ GLC_TexCoord2f(v[0], v[1]); }

void GLC_MultiTexCoord2f(GLenum target, GLfloat s, GLfloat t)
{
	int unit = (int) (target - GL_TEXTURE0);
	if (unit < 0 || unit >= kNumTexUnits)
		return;
	float* tc = gGLC.units[unit].currentTexCoord;
	tc[0] = s; tc[1] = t; tc[2] = 0; tc[3] = 1;
}

/****************************/
/*     IMMEDIATE MODE       */
/****************************/

void GLC_Begin(GLenum mode)
{
	gGLC.inBeginEnd = true;
	gGLC.immMode = mode;
	gGLC.immCount = 0;
}

static void ImmEmit(float x, float y, float z)
{
	if (!gGLC.inBeginEnd)
		return;

	if (gGLC.immCount >= gGLC.immCapacity)
	{
		int newCap = gGLC.immCapacity ? gGLC.immCapacity * 2 : 256;
		gGLC.immVerts = SDL_realloc(gGLC.immVerts, sizeof(ImmVertex) * (size_t) newCap);
		gGLC.immCapacity = newCap;
	}

	ImmVertex* v = &gGLC.immVerts[gGLC.immCount++];
	v->pos[0] = x;
	v->pos[1] = y;
	v->pos[2] = z;
	memcpy(v->normal, gGLC.currentNormal, sizeof(v->normal));
	memcpy(v->color, gGLC.currentColor, sizeof(v->color));
	v->tex0[0] = gGLC.units[0].currentTexCoord[0];
	v->tex0[1] = gGLC.units[0].currentTexCoord[1];
	v->tex1[0] = gGLC.units[1].currentTexCoord[0];
	v->tex1[1] = gGLC.units[1].currentTexCoord[1];
}

void GLC_Vertex2f(GLfloat x, GLfloat y)				{ ImmEmit(x, y, 0); }
void GLC_Vertex2fv(const GLfloat* v)				{ ImmEmit(v[0], v[1], 0); }
void GLC_Vertex3f(GLfloat x, GLfloat y, GLfloat z)	{ ImmEmit(x, y, z); }
void GLC_Vertex3fv(const GLfloat* v)				{ ImmEmit(v[0], v[1], v[2]); }

static ImmVertex* ImmScratch(int count)
{
	if (count > gGLC.immScratchCapacity)
	{
		gGLC.immScratch = SDL_realloc(gGLC.immScratch, sizeof(ImmVertex) * (size_t) count);
		gGLC.immScratchCapacity = count;
	}
	return gGLC.immScratch;
}

void GLC_End(void)
{
	if (!gGLC.inBeginEnd)
		return;
	gGLC.inBeginEnd = false;

	// Colors set inside Begin/End still update the material afterwards
	ApplyColorToMaterial();

	GLenum mode = gGLC.immMode;
	const ImmVertex* verts = gGLC.immVerts;
	int count = gGLC.immCount;

	switch (mode)
	{
		case GL_QUADS:
		{
			int numQuads = count / 4;
			ImmVertex* tri = ImmScratch(numQuads * 6);
			for (int q = 0; q < numQuads; q++)
			{
				const ImmVertex* src = &verts[q*4];
				ImmVertex* dst = &tri[q*6];
				dst[0] = src[0]; dst[1] = src[1]; dst[2] = src[2];
				dst[3] = src[0]; dst[4] = src[2]; dst[5] = src[3];
			}
			verts = tri;
			count = numQuads * 6;
			mode = GL_TRIANGLES;
			break;
		}
		case GL_QUAD_STRIP:
			count &= ~1;
			mode = GL_TRIANGLE_STRIP;
			break;
		case GL_POLYGON:
			mode = GL_TRIANGLE_FAN;
			break;
		default:
			break;
	}

	if (count <= 0)
		return;

	PrepareDraw();

	size_t bytes = sizeof(ImmVertex) * (size_t) count;
	size_t base = StreamVBOUpload(verts, bytes);
	const GLsizei stride = (GLsizei) sizeof(ImmVertex);

	SetAttribArrayEnabled(ATTR_POSITION, true);
	SetAttribArrayEnabled(ATTR_NORMAL, true);
	SetAttribArrayEnabled(ATTR_COLOR, true);
	SetAttribArrayEnabled(ATTR_TEXCOORD0, true);
	SetAttribArrayEnabled(ATTR_TEXCOORD1, true);
	glVertexAttribPointer(ATTR_POSITION,	3, GL_FLOAT, GL_FALSE, stride, (const void*) (base + offsetof(ImmVertex, pos)));
	glVertexAttribPointer(ATTR_NORMAL,		3, GL_FLOAT, GL_FALSE, stride, (const void*) (base + offsetof(ImmVertex, normal)));
	glVertexAttribPointer(ATTR_COLOR,		4, GL_FLOAT, GL_FALSE, stride, (const void*) (base + offsetof(ImmVertex, color)));
	glVertexAttribPointer(ATTR_TEXCOORD0,	2, GL_FLOAT, GL_FALSE, stride, (const void*) (base + offsetof(ImmVertex, tex0)));
	glVertexAttribPointer(ATTR_TEXCOORD1,	2, GL_FLOAT, GL_FALSE, stride, (const void*) (base + offsetof(ImmVertex, tex1)));

	glDrawArrays(mode, 0, count);
}

/****************************/
/*     CLIENT ARRAYS        */
/****************************/

static ClientArray* ClientArrayFor(GLenum array)
{
	switch (array)
	{
		case GL_VERTEX_ARRAY:			return &gGLC.vertexArray;
		case GL_NORMAL_ARRAY:			return &gGLC.normalArray;
		case GL_COLOR_ARRAY:			return &gGLC.colorArray;
		case GL_TEXTURE_COORD_ARRAY:	return &gGLC.texCoordArray[gGLC.clientActiveUnit];
		default:						return NULL;
	}
}

void GLC_EnableClientState(GLenum array)
{
	ClientArray* a = ClientArrayFor(array);
	if (a) a->enabled = true;
}

void GLC_DisableClientState(GLenum array)
{
	ClientArray* a = ClientArrayFor(array);
	if (a) a->enabled = false;
}

static void SetClientPointer(ClientArray* a, GLint size, GLenum type, GLsizei stride, const void* pointer)
{
	a->size = size;
	a->type = type;
	a->stride = stride;
	a->pointer = pointer;
}

void GLC_VertexPointer(GLint size, GLenum type, GLsizei stride, const void* pointer)
{
	SetClientPointer(&gGLC.vertexArray, size, type, stride, pointer);
}

void GLC_NormalPointer(GLenum type, GLsizei stride, const void* pointer)
{
	SetClientPointer(&gGLC.normalArray, 3, type, stride, pointer);
}

void GLC_ColorPointer(GLint size, GLenum type, GLsizei stride, const void* pointer)
{
	SetClientPointer(&gGLC.colorArray, size, type, stride, pointer);
}

void GLC_TexCoordPointer(GLint size, GLenum type, GLsizei stride, const void* pointer)
{
	SetClientPointer(&gGLC.texCoordArray[gGLC.clientActiveUnit], size, type, stride, pointer);
}

static size_t TypeSize(GLenum type)
{
	switch (type)
	{
		case GL_FLOAT:			return 4;
		case GL_UNSIGNED_BYTE:
		case GL_BYTE:			return 1;
		case GL_UNSIGNED_SHORT:
		case GL_SHORT:			return 2;
		case GL_UNSIGNED_INT:
		case GL_INT:			return 4;
		default:				return 4;
	}
}

static void BindClientArray(int attr, const ClientArray* a, GLuint numVertices, bool normalized)
{
	if (!a->enabled || !a->pointer || numVertices == 0)
	{
		SetAttribArrayEnabled(attr, false);
		return;
	}

	size_t elemSize = TypeSize(a->type) * (size_t) a->size;
	size_t stride = a->stride ? (size_t) a->stride : elemSize;
	size_t bytes = stride * (numVertices - 1) + elemSize;

	size_t offset = StreamVBOUpload(a->pointer, bytes);

	SetAttribArrayEnabled(attr, true);
	glVertexAttribPointer(attr, a->size, a->type, normalized ? GL_TRUE : GL_FALSE, (GLsizei) stride, (const void*) offset);
}

static size_t ClientArrayBytes(const ClientArray* a, GLuint numVertices)
{
	if (!a->enabled || !a->pointer || numVertices == 0)
		return 0;
	size_t elemSize = TypeSize(a->type) * (size_t) a->size;
	size_t stride = a->stride ? (size_t) a->stride : elemSize;
	return stride * (numVertices - 1) + elemSize + 16;
}

static void BindAllClientArrays(GLuint numVertices)
{
	size_t total = ClientArrayBytes(&gGLC.vertexArray, numVertices)
				 + ClientArrayBytes(&gGLC.normalArray, numVertices)
				 + ClientArrayBytes(&gGLC.colorArray, numVertices);
	for (int u = 0; u < kNumTexUnits; u++)
	{
		if (gGLC.units[u].texture2D)
			total += ClientArrayBytes(&gGLC.texCoordArray[u], numVertices);
	}
	StreamVBOReserve(total);

	BindClientArray(ATTR_POSITION, &gGLC.vertexArray, numVertices, false);

	// Normals are only consumed by lighting and sphere-map texgen
	bool needNormals = gGLC.lighting;
	for (int u = 0; u < kNumTexUnits; u++)
		needNormals |= gGLC.units[u].texture2D && gGLC.units[u].texGenS;
	if (needNormals)
		BindClientArray(ATTR_NORMAL, &gGLC.normalArray, numVertices, false);
	else
		SetAttribArrayEnabled(ATTR_NORMAL, false);

	BindClientArray(ATTR_COLOR, &gGLC.colorArray, numVertices, gGLC.colorArray.type != GL_FLOAT);

	for (int u = 0; u < kNumTexUnits; u++)
	{
		if (gGLC.units[u].texture2D)
			BindClientArray(ATTR_TEXCOORD0 + u, &gGLC.texCoordArray[u], numVertices, false);
		else
			SetAttribArrayEnabled(ATTR_TEXCOORD0 + u, false);
	}

	SetCurrentAttribs();
}

void GLC_DrawElements(GLenum mode, GLsizei count, GLenum type, const void* indices)
{
	if (count <= 0 || !indices)
		return;

			/* FIND VERTEX RANGE */

	GLuint maxIndex = 0;
	size_t indexSize;
	switch (type)
	{
		case GL_UNSIGNED_INT:
		{
			const GLuint* idx = (const GLuint*) indices;
			for (GLsizei i = 0; i < count; i++)
				if (idx[i] > maxIndex) maxIndex = idx[i];
			indexSize = 4;
			break;
		}
		case GL_UNSIGNED_SHORT:
		{
			const GLushort* idx = (const GLushort*) indices;
			for (GLsizei i = 0; i < count; i++)
				if (idx[i] > maxIndex) maxIndex = idx[i];
			indexSize = 2;
			break;
		}
		case GL_UNSIGNED_BYTE:
		{
			const GLubyte* idx = (const GLubyte*) indices;
			for (GLsizei i = 0; i < count; i++)
				if (idx[i] > maxIndex) maxIndex = idx[i];
			indexSize = 1;
			break;
		}
		default:
			return;
	}

	if (mode == GL_QUADS || mode == GL_QUAD_STRIP || mode == GL_POLYGON)
	{
		SDL_Log("GLCompat: glDrawElements with legacy primitive 0x%x is unsupported", mode);
		return;
	}

	PrepareDraw();
	BindAllClientArrays(maxIndex + 1);

	size_t indexOffset = StreamIBOUpload(indices, indexSize * (size_t) count);
	glDrawElements(mode, count, type, (const void*) indexOffset);
}

void GLC_DrawArrays(GLenum mode, GLint first, GLsizei count)
{
	if (count <= 0)
		return;

	if (mode == GL_QUADS || mode == GL_QUAD_STRIP || mode == GL_POLYGON)
	{
		// Convert through an index list
		GLsizei outCount = 0;
		GLuint* idx = NULL;
		if (mode == GL_QUADS)
		{
			int numQuads = count / 4;
			outCount = numQuads * 6;
			idx = SDL_malloc(sizeof(GLuint) * (size_t) outCount);
			for (int q = 0; q < numQuads; q++)
			{
				GLuint b = (GLuint) (first + q*4);
				idx[q*6+0] = b+0; idx[q*6+1] = b+1; idx[q*6+2] = b+2;
				idx[q*6+3] = b+0; idx[q*6+4] = b+2; idx[q*6+5] = b+3;
			}
			GLC_DrawElements(GL_TRIANGLES, outCount, GL_UNSIGNED_INT, idx);
		}
		else
		{
			outCount = (mode == GL_QUAD_STRIP) ? (count & ~1) : count;
			idx = SDL_malloc(sizeof(GLuint) * (size_t) outCount);
			for (GLsizei i = 0; i < outCount; i++)
				idx[i] = (GLuint) (first + i);
			GLC_DrawElements(mode == GL_QUAD_STRIP ? GL_TRIANGLE_STRIP : GL_TRIANGLE_FAN, outCount, GL_UNSIGNED_INT, idx);
		}
		SDL_free(idx);
		return;
	}

	PrepareDraw();
	BindAllClientArrays((GLuint) (first + count));
	glDrawArrays(mode, first, count);
}

/****************************/
/*         TEXTURES         */
/****************************/

static void* ConvBuffer(size_t bytes)
{
	if (bytes > gGLC.convBufferSize)
	{
		gGLC.convBuffer = SDL_realloc(gGLC.convBuffer, bytes);
		gGLC.convBufferSize = bytes;
	}
	return gGLC.convBuffer;
}

static bool InternalFormatHasAlpha(GLint internalFormat)
{
	switch (internalFormat)
	{
		case GL_RGB:
		case GL_RGB8:
		case 0x8050:	// GL_RGB5
		case 3:			// legacy "components" value
		case GL_BGR:
			return false;
		default:
			return true;
	}
}

static bool InternalFormatIs16Bit(GLint internalFormat)
{
	return internalFormat == GL_RGB5_A1 || internalFormat == 0x8050 /*GL_RGB5*/;
}

// Converts any source layout the game uses to tightly packed RGBA8 or RGBA5551.
// Returns the GL type to upload with (GL_UNSIGNED_BYTE or GL_UNSIGNED_SHORT_5_5_5_1).
static const void* ConvertPixels(GLsizei width, GLsizei height, GLint internalFormat,
								 GLenum format, GLenum type, const void* pixels, GLenum* outType)
{
	const bool keepAlpha = InternalFormatHasAlpha(internalFormat);
	const size_t numPixels = (size_t) width * (size_t) height;
	const int rowLength = gGLC.unpackRowLength > 0 ? gGLC.unpackRowLength : width;
	const int align = gGLC.unpackAlignment > 0 ? gGLC.unpackAlignment : 4;

	if (!pixels)
	{
		*outType = InternalFormatIs16Bit(internalFormat) ? GL_UNSIGNED_SHORT_5_5_5_1 : GL_UNSIGNED_BYTE;
		return NULL;
	}

			/* 16-BIT SOURCES */

	if (type == GL_UNSIGNED_SHORT_1_5_5_5_REV)
	{
		size_t srcRowBytes = ((size_t) rowLength * 2 + (size_t) align - 1) / (size_t) align * (size_t) align;
		uint16_t* out = ConvBuffer(numPixels * 2);
		for (GLsizei y = 0; y < height; y++)
		{
			const uint16_t* src = (const uint16_t*) ((const uint8_t*) pixels + srcRowBytes * (size_t) y);
			uint16_t* dst = out + (size_t) y * (size_t) width;
			for (GLsizei x = 0; x < width; x++)
			{
				uint16_t p = src[x];
				uint16_t c0 = p & 0x1F;			// B for BGRA, R for RGBA
				uint16_t c1 = (p >> 5) & 0x1F;	// G
				uint16_t c2 = (p >> 10) & 0x1F;	// R for BGRA, B for RGBA
				uint16_t a = keepAlpha ? ((p >> 15) & 1) : 1;
				uint16_t r, b;
				if (format == GL_BGRA)
				{
					r = c2; b = c0;
				}
				else
				{
					r = c0; b = c2;
				}
				dst[x] = (uint16_t) ((r << 11) | (c1 << 6) | (b << 1) | a);
			}
		}
		*outType = GL_UNSIGNED_SHORT_5_5_5_1;
		return out;
	}

			/* 8-BIT-PER-CHANNEL SOURCES */

	int srcChannels;
	int rIdx = 0, gIdx = 1, bIdx = 2, aIdx = 3;
	switch (format)
	{
		case GL_RGBA:
			srcChannels = 4;
			break;
		case GL_BGRA:
			srcChannels = 4;
			rIdx = 2; bIdx = 0;
			if (type == GL_UNSIGNED_INT_8_8_8_8)		// big-endian packing: A,R,G,B in memory on LE
			{
				aIdx = 0; rIdx = 1; gIdx = 2; bIdx = 3;
			}
			break;
		case GL_RGB:
			srcChannels = 3;
			aIdx = -1;
			break;
		case GL_BGR:
			srcChannels = 3;
			rIdx = 2; bIdx = 0; aIdx = -1;
			break;
		case GL_LUMINANCE:
			srcChannels = 1;
			rIdx = gIdx = bIdx = 0; aIdx = -1;
			break;
		case GL_LUMINANCE_ALPHA:
			srcChannels = 2;
			rIdx = gIdx = bIdx = 0; aIdx = 1;
			break;
		case GL_ALPHA:
			srcChannels = 1;
			rIdx = gIdx = bIdx = -1; aIdx = 0;
			break;
		default:
			srcChannels = 4;
			break;
	}

	if (format == GL_RGBA && type == GL_UNSIGNED_INT_8_8_8_8)
	{
		aIdx = 0; bIdx = 1; gIdx = 2; rIdx = 3;
	}

	size_t srcRowBytes = ((size_t) rowLength * (size_t) srcChannels + (size_t) align - 1) / (size_t) align * (size_t) align;

	if (InternalFormatIs16Bit(internalFormat))
	{
		// Keep 16-bit textures 16-bit, as the game asked for them.
		uint16_t* out = ConvBuffer(numPixels * 2);
		for (GLsizei y = 0; y < height; y++)
		{
			const uint8_t* src = (const uint8_t*) pixels + srcRowBytes * (size_t) y;
			uint16_t* dst = out + (size_t) y * (size_t) width;
			for (GLsizei x = 0; x < width; x++, src += srcChannels)
			{
				uint8_t r = rIdx >= 0 ? src[rIdx] : 255;
				uint8_t g = gIdx >= 0 ? src[gIdx] : 255;
				uint8_t b = bIdx >= 0 ? src[bIdx] : 255;
				uint8_t a = (keepAlpha && aIdx >= 0) ? src[aIdx] : 255;
				dst[x] = (uint16_t) (((r >> 3) << 11) | ((g >> 3) << 6) | ((b >> 3) << 1) | (a >= 128 ? 1 : 0));
			}
		}
		*outType = GL_UNSIGNED_SHORT_5_5_5_1;
		return out;
	}

	uint8_t* out = ConvBuffer(numPixels * 4);
	for (GLsizei y = 0; y < height; y++)
	{
		const uint8_t* src = (const uint8_t*) pixels + srcRowBytes * (size_t) y;
		uint8_t* dst = out + (size_t) y * (size_t) width * 4;
		for (GLsizei x = 0; x < width; x++, src += srcChannels, dst += 4)
		{
			dst[0] = rIdx >= 0 ? src[rIdx] : 255;
			dst[1] = gIdx >= 0 ? src[gIdx] : 255;
			dst[2] = bIdx >= 0 ? src[bIdx] : 255;
			dst[3] = (keepAlpha && aIdx >= 0) ? src[aIdx] : 255;
		}
	}
	*outType = GL_UNSIGNED_BYTE;
	return out;
}

void GLC_TexImage2D(GLenum target, GLint level, GLint internalFormat, GLsizei width, GLsizei height,
					GLint border, GLenum format, GLenum type, const void* pixels)
{
	(void) border;

	GLenum uploadType;
	const void* data = ConvertPixels(width, height, internalFormat, format, type, pixels, &uploadType);

	if (uploadType == GL_UNSIGNED_SHORT_5_5_5_1)
		glTexImage2D(target, level, GL_RGB5_A1, width, height, 0, GL_RGBA, GL_UNSIGNED_SHORT_5_5_5_1, data);
	else
		glTexImage2D(target, level, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
}

void GLC_TexSubImage2D(GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height,
					   GLenum format, GLenum type, const void* pixels)
{
	// Sub-uploads keep the alpha channel; the game only uses full uploads.
	GLenum uploadType;
	GLint pseudoInternal = (type == GL_UNSIGNED_SHORT_1_5_5_5_REV) ? GL_RGB5_A1 : GL_RGBA;
	const void* data = ConvertPixels(width, height, pseudoInternal, format, type, pixels, &uploadType);
	glTexSubImage2D(target, level, xoffset, yoffset, width, height, GL_RGBA, uploadType, data);
}

static GLint FixWrapMode(GLenum pname, GLint param)
{
	if ((pname == GL_TEXTURE_WRAP_S || pname == GL_TEXTURE_WRAP_T) && param == GL_CLAMP)
		return GL_CLAMP_TO_EDGE;
	return param;
}

void GLC_TexParameteri(GLenum target, GLenum pname, GLint param)
{
	glTexParameteri(target, pname, FixWrapMode(pname, param));
}

void GLC_TexParameterf(GLenum target, GLenum pname, GLfloat param)
{
	if (pname == GL_TEXTURE_WRAP_S || pname == GL_TEXTURE_WRAP_T
		|| pname == GL_TEXTURE_MIN_FILTER || pname == GL_TEXTURE_MAG_FILTER)
	{
		glTexParameteri(target, pname, FixWrapMode(pname, (GLint) param));
	}
	else
	{
		glTexParameterf(target, pname, param);
	}
}

/****************************/
/*       DEPTH PROBE        */
/****************************/

bool GLC_DepthProbe(int x, int y, float windowDepth, bool issueNewProbe, bool* outVisible)
{
	if (!gGLC.initialized)
		return false;

	bool haveResult = false;

			/* COLLECT ANY FINISHED PROBE */

	for (int i = 0; i < 2; i++)
	{
		if (!gGLC.probePending[i])
			continue;
		GLuint available = 0;
		glGetQueryObjectuiv(gGLC.probeQueries[i], GL_QUERY_RESULT_AVAILABLE, &available);
		if (available)
		{
			GLuint passed = 0;
			glGetQueryObjectuiv(gGLC.probeQueries[i], GL_QUERY_RESULT, &passed);
			gGLC.probePending[i] = false;
			*outVisible = passed != 0;
			haveResult = true;
		}
	}

	if (!issueNewProbe)
		return haveResult;

	int slot = gGLC.probeNext;
	if (gGLC.probePending[slot])
		return haveResult;			// GPU is behind; skip this probe
	gGLC.probeNext = (slot + 1) % 2;

			/* DRAW A 1-PIXEL QUAD AT THE THRESHOLD DEPTH */

	GLint vp[4];
	glGetIntegerv(GL_VIEWPORT, vp);
	if (vp[2] <= 0 || vp[3] <= 0)
		return haveResult;

	float x0 = 2.0f * ((float) (x - vp[0])) / (float) vp[2] - 1.0f;
	float y0 = 2.0f * ((float) (y - vp[1])) / (float) vp[3] - 1.0f;
	float x1 = 2.0f * ((float) (x + 1 - vp[0])) / (float) vp[2] - 1.0f;
	float y1 = 2.0f * ((float) (y + 1 - vp[1])) / (float) vp[3] - 1.0f;
	float zNDC = windowDepth * 2.0f - 1.0f;

	const float quad[6*3] =
	{
		0,0,zNDC,	1,0,zNDC,	1,1,zNDC,
		0,0,zNDC,	1,1,zNDC,	0,1,zNDC,
	};

	size_t base = StreamVBOUpload(quad, sizeof(quad));

	glUseProgram(gGLC.probeProgram);
	gGLC.currentProgram = NULL;
	const float rect[4] = { x0, y0, x1, y1 };
	glUniform4fv(gGLC.probeUPos, 1, rect);

	for (int a = 1; a < NUM_ATTRS; a++)
		SetAttribArrayEnabled(a, false);
	SetAttribArrayEnabled(ATTR_POSITION, true);
	glVertexAttribPointer(ATTR_POSITION, 3, GL_FLOAT, GL_FALSE, 0, (const void*) base);

	GLboolean wasDepthTest = gGLC.depthTest;
	GLboolean wasBlend = gGLC.blend;
	if (!wasDepthTest) glEnable(GL_DEPTH_TEST);
	if (wasBlend) glDisable(GL_BLEND);
	glDepthFunc(GL_LEQUAL);
	glDepthMask(GL_FALSE);
	glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);

	glBeginQuery(GL_ANY_SAMPLES_PASSED, gGLC.probeQueries[slot]);
	glDrawArrays(GL_TRIANGLES, 0, 6);
	glEndQuery(GL_ANY_SAMPLES_PASSED);
	gGLC.probePending[slot] = true;

	glColorMask(gGLC.colorMask[0], gGLC.colorMask[1], gGLC.colorMask[2], gGLC.colorMask[3]);
	glDepthMask(gGLC.depthWriteMask);
	glDepthFunc(GL_LESS);
	if (!wasDepthTest) glDisable(GL_DEPTH_TEST);
	if (wasBlend) glEnable(GL_BLEND);

	return haveResult;
}

#endif // B2_GLCOMPAT
