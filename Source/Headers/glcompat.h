//
// glcompat.h
// Bugdom 2
//
// Single OpenGL include point for the game.
//
// Bugdom 2 was written against the OpenGL 1.x fixed-function pipeline (lighting,
// fog, texture environments, sphere-map texgen, immediate mode, client-side
// vertex arrays, matrix stacks). Those entry points don't exist in OpenGL ES 3.0
// (Android, iOS via ANGLE, tvOS) nor in desktop core profiles (macOS 4.1 core,
// Windows/Linux 3.3 core).
//
// Unless B2_LEGACY_GL is defined, this header includes the platform's modern GL
// headers and redirects every legacy entry point used by the game to GLCompat.c,
// which emulates the fixed-function pipeline with a small cache of generated
// shader programs. Game code keeps calling glBegin/glLightfv/glTexEnvi/etc.
//
// B2_LEGACY_GL (desktop only) builds the original fixed-function path, which is
// kept for A/B comparisons of the emulation against the reference renderer.
//

#pragma once

#include <SDL3/SDL.h>

#if defined(__ANDROID__) || defined(__IOS__) || defined(__TVOS__) || defined(B2_USE_GLES3)
	#define B2_GLES 1
#else
	#define B2_GLES 0
#endif

#if defined(B2_LEGACY_GL) && B2_GLES
	#error "B2_LEGACY_GL is only available with desktop OpenGL"
#endif

#if defined(B2_LEGACY_GL)
	#define B2_GLCOMPAT 0
#else
	#define B2_GLCOMPAT 1
#endif

/****************************/
/*    PLATFORM GL HEADERS   */
/****************************/

#if !B2_GLCOMPAT
	#include <SDL3/SDL_opengl.h>
	#include <SDL3/SDL_opengl_glext.h>
	#define B2_GL_LOADER 0
#elif B2_GLES
	#define B2_GL_LOADER 0
	#if defined(B2_IOS_ANGLE)
		#include <GLES3/gl3.h>
	#elif defined(__IOS__) || defined(__TVOS__)
		#include <OpenGLES/ES3/gl.h>
	#else
		#include <GLES3/gl3.h>
	#endif
#elif defined(__APPLE__)
	#define B2_GL_LOADER 0
	#include <OpenGL/gl3.h>
#else
	// Windows' opengl32.dll only exports GL 1.1; GLCompat.c loads the rest.
	#define B2_GL_LOADER 1
	#include <SDL3/SDL_opengl.h>
	#include <SDL3/SDL_opengl_glext.h>
#endif

#if B2_GLCOMPAT

#ifndef GL_SILENCE_DEPRECATION
#define GL_SILENCE_DEPRECATION 1
#endif

#if B2_GLES
typedef double GLdouble;
#endif

/****************************/
/*   LEGACY ENUM VALUES     */
/****************************/
//
// Exact Khronos values for legacy enums that modern headers omit.
//

#ifndef GL_QUADS
#define GL_QUADS							0x0007
#endif
#ifndef GL_QUAD_STRIP
#define GL_QUAD_STRIP						0x0008
#endif
#ifndef GL_POLYGON
#define GL_POLYGON							0x0009
#endif
#ifndef GL_CURRENT_COLOR
#define GL_CURRENT_COLOR					0x0B00
#endif
#ifndef GL_CURRENT_NORMAL
#define GL_CURRENT_NORMAL					0x0B02
#endif
#ifndef GL_CURRENT_TEXTURE_COORDS
#define GL_CURRENT_TEXTURE_COORDS			0x0B03
#endif
#ifndef GL_LIGHTING
#define GL_LIGHTING							0x0B50
#endif
#ifndef GL_LIGHT_MODEL_LOCAL_VIEWER
#define GL_LIGHT_MODEL_LOCAL_VIEWER			0x0B51
#endif
#ifndef GL_LIGHT_MODEL_TWO_SIDE
#define GL_LIGHT_MODEL_TWO_SIDE				0x0B52
#endif
#ifndef GL_LIGHT_MODEL_AMBIENT
#define GL_LIGHT_MODEL_AMBIENT				0x0B53
#endif
#ifndef GL_COLOR_MATERIAL
#define GL_COLOR_MATERIAL					0x0B57
#endif
#ifndef GL_FOG
#define GL_FOG								0x0B60
#endif
#ifndef GL_FOG_DENSITY
#define GL_FOG_DENSITY						0x0B62
#endif
#ifndef GL_FOG_START
#define GL_FOG_START						0x0B63
#endif
#ifndef GL_FOG_END
#define GL_FOG_END							0x0B64
#endif
#ifndef GL_FOG_MODE
#define GL_FOG_MODE							0x0B65
#endif
#ifndef GL_FOG_COLOR
#define GL_FOG_COLOR						0x0B66
#endif
#ifndef GL_NORMALIZE
#define GL_NORMALIZE						0x0BA1
#endif
#ifndef GL_MODELVIEW_MATRIX
#define GL_MODELVIEW_MATRIX					0x0BA6
#endif
#ifndef GL_PROJECTION_MATRIX
#define GL_PROJECTION_MATRIX				0x0BA7
#endif
#ifndef GL_TEXTURE_MATRIX
#define GL_TEXTURE_MATRIX					0x0BA8
#endif
#ifndef GL_ALPHA_TEST
#define GL_ALPHA_TEST						0x0BC0
#endif
#ifndef GL_ALPHA_TEST_FUNC
#define GL_ALPHA_TEST_FUNC					0x0BC1
#endif
#ifndef GL_ALPHA_TEST_REF
#define GL_ALPHA_TEST_REF					0x0BC2
#endif
#ifndef GL_BLEND_DST
#define GL_BLEND_DST						0x0BE0
#endif
#ifndef GL_BLEND_SRC
#define GL_BLEND_SRC						0x0BE1
#endif
#ifndef GL_PERSPECTIVE_CORRECTION_HINT
#define GL_PERSPECTIVE_CORRECTION_HINT		0x0C50
#endif
#ifndef GL_FOG_HINT
#define GL_FOG_HINT							0x0C54
#endif
#ifndef GL_TEXTURE_GEN_S
#define GL_TEXTURE_GEN_S					0x0C60
#endif
#ifndef GL_TEXTURE_GEN_T
#define GL_TEXTURE_GEN_T					0x0C61
#endif
#ifndef GL_TEXTURE_GEN_R
#define GL_TEXTURE_GEN_R					0x0C62
#endif
#ifndef GL_TEXTURE_GEN_Q
#define GL_TEXTURE_GEN_Q					0x0C63
#endif
#ifndef GL_ADD
#define GL_ADD								0x0104
#endif
#ifndef GL_STACK_OVERFLOW
#define GL_STACK_OVERFLOW					0x0503
#endif
#ifndef GL_STACK_UNDERFLOW
#define GL_STACK_UNDERFLOW					0x0504
#endif
#ifndef GL_EXP
#define GL_EXP								0x0800
#endif
#ifndef GL_EXP2
#define GL_EXP2								0x0801
#endif
#ifndef GL_AMBIENT
#define GL_AMBIENT							0x1200
#endif
#ifndef GL_DIFFUSE
#define GL_DIFFUSE							0x1201
#endif
#ifndef GL_SPECULAR
#define GL_SPECULAR							0x1202
#endif
#ifndef GL_POSITION
#define GL_POSITION							0x1203
#endif
#ifndef GL_SPOT_DIRECTION
#define GL_SPOT_DIRECTION					0x1204
#endif
#ifndef GL_SPOT_EXPONENT
#define GL_SPOT_EXPONENT					0x1205
#endif
#ifndef GL_SPOT_CUTOFF
#define GL_SPOT_CUTOFF						0x1206
#endif
#ifndef GL_CONSTANT_ATTENUATION
#define GL_CONSTANT_ATTENUATION				0x1207
#endif
#ifndef GL_LINEAR_ATTENUATION
#define GL_LINEAR_ATTENUATION				0x1208
#endif
#ifndef GL_QUADRATIC_ATTENUATION
#define GL_QUADRATIC_ATTENUATION			0x1209
#endif
#ifndef GL_EMISSION
#define GL_EMISSION							0x1600
#endif
#ifndef GL_SHININESS
#define GL_SHININESS						0x1601
#endif
#ifndef GL_AMBIENT_AND_DIFFUSE
#define GL_AMBIENT_AND_DIFFUSE				0x1602
#endif
#ifndef GL_MODELVIEW
#define GL_MODELVIEW						0x1700
#endif
#ifndef GL_PROJECTION
#define GL_PROJECTION						0x1701
#endif
#ifndef GL_TEXTURE
#define GL_TEXTURE							0x1702
#endif
#ifndef GL_POINT
#define GL_POINT							0x1B00
#endif
#ifndef GL_LINE
#define GL_LINE								0x1B01
#endif
#ifndef GL_FILL
#define GL_FILL								0x1B02
#endif
#ifndef GL_FLAT
#define GL_FLAT								0x1D00
#endif
#ifndef GL_SMOOTH
#define GL_SMOOTH							0x1D01
#endif
#ifndef GL_S
#define GL_S								0x2000
#endif
#ifndef GL_T
#define GL_T								0x2001
#endif
#ifndef GL_R
#define GL_R								0x2002
#endif
#ifndef GL_Q
#define GL_Q								0x2003
#endif
#ifndef GL_MODULATE
#define GL_MODULATE							0x2100
#endif
#ifndef GL_DECAL
#define GL_DECAL							0x2101
#endif
#ifndef GL_TEXTURE_ENV_MODE
#define GL_TEXTURE_ENV_MODE					0x2200
#endif
#ifndef GL_TEXTURE_ENV_COLOR
#define GL_TEXTURE_ENV_COLOR				0x2201
#endif
#ifndef GL_TEXTURE_ENV
#define GL_TEXTURE_ENV						0x2300
#endif
#ifndef GL_EYE_LINEAR
#define GL_EYE_LINEAR						0x2400
#endif
#ifndef GL_OBJECT_LINEAR
#define GL_OBJECT_LINEAR					0x2401
#endif
#ifndef GL_SPHERE_MAP
#define GL_SPHERE_MAP						0x2402
#endif
#ifndef GL_TEXTURE_GEN_MODE
#define GL_TEXTURE_GEN_MODE					0x2500
#endif
#ifndef GL_CLAMP
#define GL_CLAMP							0x2900
#endif
#ifndef GL_LIGHT0
#define GL_LIGHT0							0x4000
#endif
#ifndef GL_RESCALE_NORMAL
#define GL_RESCALE_NORMAL					0x803A
#endif
#ifndef GL_VERTEX_ARRAY
#define GL_VERTEX_ARRAY						0x8074
#endif
#ifndef GL_NORMAL_ARRAY
#define GL_NORMAL_ARRAY						0x8075
#endif
#ifndef GL_COLOR_ARRAY
#define GL_COLOR_ARRAY						0x8076
#endif
#ifndef GL_TEXTURE_COORD_ARRAY
#define GL_TEXTURE_COORD_ARRAY				0x8078
#endif
#ifndef GL_BGRA
#define GL_BGRA								0x80E1
#endif
#ifndef GL_BGRA_EXT
#define GL_BGRA_EXT							0x80E1
#endif
#ifndef GL_BGR
#define GL_BGR								0x80E0
#endif
#ifndef GL_UNSIGNED_SHORT_1_5_5_5_REV
#define GL_UNSIGNED_SHORT_1_5_5_5_REV		0x8366
#endif
#ifndef GL_UNSIGNED_INT_8_8_8_8
#define GL_UNSIGNED_INT_8_8_8_8				0x8035
#endif
#ifndef GL_UNSIGNED_INT_8_8_8_8_REV
#define GL_UNSIGNED_INT_8_8_8_8_REV			0x8367
#endif
#ifndef GL_TEXTURE0_ARB
#define GL_TEXTURE0_ARB						0x84C0
#endif
#ifndef GL_TEXTURE1_ARB
#define GL_TEXTURE1_ARB						0x84C1
#endif
#ifndef GL_COMBINE
#define GL_COMBINE							0x8570
#endif
#ifndef GL_COMBINE_RGB
#define GL_COMBINE_RGB						0x8571
#endif
#ifndef GL_COMBINE_ALPHA
#define GL_COMBINE_ALPHA					0x8572
#endif
#ifndef GL_ADD_SIGNED
#define GL_ADD_SIGNED						0x8574
#endif
#ifndef GL_INTERPOLATE
#define GL_INTERPOLATE						0x8575
#endif
#ifndef GL_LUMINANCE
#define GL_LUMINANCE						0x1909
#endif
#ifndef GL_LUMINANCE_ALPHA
#define GL_LUMINANCE_ALPHA					0x190A
#endif

/****************************/
/*    EMULATION ENTRY POINTS */
/****************************/

#ifdef __cplusplus
extern "C" {
#endif

void		GLC_Init(void);
void		GLC_Shutdown(void);
const char*	GLC_GetBackendName(void);

void		GLC_Enable(GLenum cap);
void		GLC_Disable(GLenum cap);
GLboolean	GLC_IsEnabled(GLenum cap);
void		GLC_GetFloatv(GLenum pname, GLfloat* params);
void		GLC_GetIntegerv(GLenum pname, GLint* params);
void		GLC_GetBooleanv(GLenum pname, GLboolean* params);
void		GLC_Hint(GLenum target, GLenum mode);
void		GLC_ShadeModel(GLenum mode);
void		GLC_BlendFunc(GLenum sfactor, GLenum dfactor);
void		GLC_DepthMask(GLboolean flag);
void		GLC_ColorMask(GLboolean r, GLboolean g, GLboolean b, GLboolean a);
void		GLC_PolygonMode(GLenum face, GLenum mode);
void		GLC_LineWidth(GLfloat width);
void		GLC_PixelStorei(GLenum pname, GLint param);
void		GLC_ActiveTexture(GLenum texture);
void		GLC_ClientActiveTexture(GLenum texture);

void		GLC_MatrixMode(GLenum mode);
void		GLC_LoadIdentity(void);
void		GLC_LoadMatrixf(const GLfloat* m);
void		GLC_MultMatrixf(const GLfloat* m);
void		GLC_PushMatrix(void);
void		GLC_PopMatrix(void);
void		GLC_Translatef(GLfloat x, GLfloat y, GLfloat z);
void		GLC_Rotatef(GLfloat angle, GLfloat x, GLfloat y, GLfloat z);
void		GLC_Scalef(GLfloat x, GLfloat y, GLfloat z);
void		GLC_Ortho(GLdouble l, GLdouble r, GLdouble b, GLdouble t, GLdouble n, GLdouble f);
void		GLC_Frustum(GLdouble l, GLdouble r, GLdouble b, GLdouble t, GLdouble n, GLdouble f);

void		GLC_Begin(GLenum mode);
void		GLC_End(void);
void		GLC_Vertex2f(GLfloat x, GLfloat y);
void		GLC_Vertex2fv(const GLfloat* v);
void		GLC_Vertex3f(GLfloat x, GLfloat y, GLfloat z);
void		GLC_Vertex3fv(const GLfloat* v);
void		GLC_Color3f(GLfloat r, GLfloat g, GLfloat b);
void		GLC_Color3fv(const GLfloat* v);
void		GLC_Color4f(GLfloat r, GLfloat g, GLfloat b, GLfloat a);
void		GLC_Color4fv(const GLfloat* v);
void		GLC_Color4ub(GLubyte r, GLubyte g, GLubyte b, GLubyte a);
void		GLC_Normal3f(GLfloat x, GLfloat y, GLfloat z);
void		GLC_Normal3fv(const GLfloat* v);
void		GLC_TexCoord2f(GLfloat s, GLfloat t);
void		GLC_TexCoord2fv(const GLfloat* v);
void		GLC_MultiTexCoord2f(GLenum target, GLfloat s, GLfloat t);

void		GLC_Lightfv(GLenum light, GLenum pname, const GLfloat* params);
void		GLC_Lightf(GLenum light, GLenum pname, GLfloat param);
void		GLC_LightModelfv(GLenum pname, const GLfloat* params);
void		GLC_LightModeli(GLenum pname, GLint param);
void		GLC_Materialfv(GLenum face, GLenum pname, const GLfloat* params);
void		GLC_Materialf(GLenum face, GLenum pname, GLfloat param);
void		GLC_ColorMaterial(GLenum face, GLenum mode);
void		GLC_Fogf(GLenum pname, GLfloat param);
void		GLC_Fogi(GLenum pname, GLint param);
void		GLC_Fogfv(GLenum pname, const GLfloat* params);
void		GLC_TexEnvi(GLenum target, GLenum pname, GLint param);
void		GLC_TexEnvf(GLenum target, GLenum pname, GLfloat param);
void		GLC_TexEnvfv(GLenum target, GLenum pname, const GLfloat* params);
void		GLC_TexGeni(GLenum coord, GLenum pname, GLint param);
void		GLC_AlphaFunc(GLenum func, GLfloat ref);

void		GLC_EnableClientState(GLenum array);
void		GLC_DisableClientState(GLenum array);
void		GLC_VertexPointer(GLint size, GLenum type, GLsizei stride, const void* pointer);
void		GLC_NormalPointer(GLenum type, GLsizei stride, const void* pointer);
void		GLC_ColorPointer(GLint size, GLenum type, GLsizei stride, const void* pointer);
void		GLC_TexCoordPointer(GLint size, GLenum type, GLsizei stride, const void* pointer);
void		GLC_DrawElements(GLenum mode, GLsizei count, GLenum type, const void* indices);
void		GLC_DrawArrays(GLenum mode, GLint first, GLsizei count);

void		GLC_TexImage2D(GLenum target, GLint level, GLint internalFormat, GLsizei width, GLsizei height,
							GLint border, GLenum format, GLenum type, const void* pixels);
void		GLC_TexSubImage2D(GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height,
							GLenum format, GLenum type, const void* pixels);
void		GLC_TexParameteri(GLenum target, GLenum pname, GLint param);
void		GLC_TexParameterf(GLenum target, GLenum pname, GLfloat param);

			// Asynchronous replacement for glReadPixels(GL_DEPTH_COMPONENT) visibility tests.
			// Issues an occlusion query for window pixel (x,y) (GL convention: 0,0 is bottom-left)
			// that passes where the depth buffer is >= windowDepth. Returns true and writes
			// *outVisible once a previously issued probe's result is available.
bool		GLC_DepthProbe(int x, int y, float windowDepth, bool issueNewProbe, bool* outVisible);

#ifdef __cplusplus
}
#endif

/****************************/
/*      REDIRECTIONS        */
/****************************/

#ifndef GLC_IMPLEMENTATION

#define glEnable					GLC_Enable
#define glDisable					GLC_Disable
#define glIsEnabled					GLC_IsEnabled
#define glGetFloatv					GLC_GetFloatv
#define glGetIntegerv				GLC_GetIntegerv
#define glGetBooleanv				GLC_GetBooleanv
#define glHint						GLC_Hint
#define glShadeModel				GLC_ShadeModel
#define glBlendFunc					GLC_BlendFunc
#define glDepthMask					GLC_DepthMask
#define glColorMask					GLC_ColorMask
#define glPolygonMode				GLC_PolygonMode
#define glLineWidth					GLC_LineWidth
#define glPixelStorei				GLC_PixelStorei
#define glActiveTexture				GLC_ActiveTexture
#define glActiveTextureARB			GLC_ActiveTexture
#define glClientActiveTexture		GLC_ClientActiveTexture
#define glClientActiveTextureARB	GLC_ClientActiveTexture

#define glMatrixMode				GLC_MatrixMode
#define glLoadIdentity				GLC_LoadIdentity
#define glLoadMatrixf				GLC_LoadMatrixf
#define glMultMatrixf				GLC_MultMatrixf
#define glPushMatrix				GLC_PushMatrix
#define glPopMatrix					GLC_PopMatrix
#define glTranslatef				GLC_Translatef
#define glRotatef					GLC_Rotatef
#define glScalef					GLC_Scalef
#define glOrtho						GLC_Ortho
#define glFrustum					GLC_Frustum

#define glBegin						GLC_Begin
#define glEnd						GLC_End
#define glVertex2f					GLC_Vertex2f
#define glVertex2fv					GLC_Vertex2fv
#define glVertex3f					GLC_Vertex3f
#define glVertex3fv					GLC_Vertex3fv
#define glColor3f					GLC_Color3f
#define glColor3fv					GLC_Color3fv
#define glColor4f					GLC_Color4f
#define glColor4fv					GLC_Color4fv
#define glColor4ub					GLC_Color4ub
#define glNormal3f					GLC_Normal3f
#define glNormal3fv					GLC_Normal3fv
#define glTexCoord2f				GLC_TexCoord2f
#define glTexCoord2fv				GLC_TexCoord2fv
#define glMultiTexCoord2f			GLC_MultiTexCoord2f
#define glMultiTexCoord2fARB		GLC_MultiTexCoord2f

#define glLightfv					GLC_Lightfv
#define glLightf					GLC_Lightf
#define glLightModelfv				GLC_LightModelfv
#define glLightModeli				GLC_LightModeli
#define glMaterialfv				GLC_Materialfv
#define glMaterialf					GLC_Materialf
#define glColorMaterial				GLC_ColorMaterial
#define glFogf						GLC_Fogf
#define glFogi						GLC_Fogi
#define glFogfv						GLC_Fogfv
#define glTexEnvi					GLC_TexEnvi
#define glTexEnvf					GLC_TexEnvf
#define glTexEnvfv					GLC_TexEnvfv
#define glTexGeni					GLC_TexGeni
#define glAlphaFunc					GLC_AlphaFunc

#define glEnableClientState			GLC_EnableClientState
#define glDisableClientState		GLC_DisableClientState
#define glVertexPointer				GLC_VertexPointer
#define glNormalPointer				GLC_NormalPointer
#define glColorPointer				GLC_ColorPointer
#define glTexCoordPointer			GLC_TexCoordPointer
#define glDrawElements				GLC_DrawElements
#define glDrawArrays				GLC_DrawArrays

#define glTexImage2D				GLC_TexImage2D
#define glTexSubImage2D				GLC_TexSubImage2D
#define glTexParameteri				GLC_TexParameteri
#define glTexParameterf				GLC_TexParameterf

#endif // GLC_IMPLEMENTATION

#else // !B2_GLCOMPAT

			// Legacy path: GL 1.3 multitexture entry points must be fetched at runtime on Windows.
#ifdef __cplusplus
extern "C" {
#endif
extern PFNGLACTIVETEXTUREPROC gGlActiveTextureProc;
extern PFNGLCLIENTACTIVETEXTUREARBPROC gGlClientActiveTextureProc;
#ifdef __cplusplus
}
#endif

#define glActiveTextureARB			gGlActiveTextureProc
#define glClientActiveTextureARB	gGlClientActiveTextureProc

#endif // B2_GLCOMPAT
