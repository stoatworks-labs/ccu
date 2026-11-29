#pragma once

#include <FFGLSDK.h>

namespace ccu
{
/**
	The host's GL state, saved on the way into a GL entry point and put back
	on the way out, by whichever return. Standards' guard, with this
	plugin's two texture units.

	Resolume renders the rest of the composition with whatever context it gets
	back, and every `ffglex::Scoped*` binding resets to 0 on exit rather than
	to what the host had. Before this guard a frame left the host with no
	program, no vertex array, texture units 0 and 1 unbound, the active unit
	moved to 0, its read framebuffer replaced by its draw framebuffer, and --
	on any frame that allocated the linear buffer -- a clear colour of
	transparent black; InitGL left no vertex array and no array buffer bound.
	None of that shows in an offline harness that sets its own state before
	every frame.

	The other way round as well: blending, depth, scissor and culling are off
	for this plugin's passes, every colour channel is written, and the
	pixel-store state the linear buffer's allocation assumes (no pixel buffer
	bound, rows packed tight) is set. A host's blend mixed the output into
	whatever its framebuffer held, a scissor clipped both passes, and a bound
	pixel-unpack buffer made the linear buffer's allocation read its storage
	out of the host's buffer, which fails: the buffer never existed and every
	frame failed.

	`cctest --glstate` dirties all of it, initialises, draws and deinitialises
	under it, and compares the state and the picture.
*/
class HostGLState
{
public:
	/// `restoreOnExit` false leaves the state as the passes left it: the
	/// negative control for `cctest --glstate` (`model::kPerturbLeaveGLState`). The
	/// plugin always passes true.
	explicit HostGLState( bool restore = true ) : restoreOnExit( restore )
	{
		glGetIntegerv( GL_DRAW_FRAMEBUFFER_BINDING, &drawFramebuffer );
		glGetIntegerv( GL_READ_FRAMEBUFFER_BINDING, &readFramebuffer );
		glGetIntegerv( GL_VIEWPORT, viewport );
		glGetFloatv( GL_COLOR_CLEAR_VALUE, clearColour );
		glGetBooleanv( GL_COLOR_WRITEMASK, colourMask );
		blend       = glIsEnabled( GL_BLEND );
		depthTest   = glIsEnabled( GL_DEPTH_TEST );
		scissorTest = glIsEnabled( GL_SCISSOR_TEST );
		cullFace    = glIsEnabled( GL_CULL_FACE );
		glGetIntegerv( GL_CURRENT_PROGRAM, &program );
		glGetIntegerv( GL_VERTEX_ARRAY_BINDING, &vertexArray );
		glGetIntegerv( GL_ARRAY_BUFFER_BINDING, &arrayBuffer );
		glGetIntegerv( GL_ACTIVE_TEXTURE, &activeTexture );
		for( int unit = 0; unit < kUnits; ++unit )
		{
			glActiveTexture( static_cast< GLenum >( GL_TEXTURE0 + unit ) );
			glGetIntegerv( GL_TEXTURE_BINDING_2D, &texture2D[ unit ] );
		}
		glActiveTexture( GL_TEXTURE0 );
		glGetIntegerv( GL_PIXEL_PACK_BUFFER_BINDING, &packBuffer );
		glGetIntegerv( GL_PIXEL_UNPACK_BUFFER_BINDING, &unpackBuffer );
		for( int i = 0; i < kStores; ++i )
			glGetIntegerv( kStore[ i ], &store[ i ] );

		glDisable( GL_BLEND );
		glDisable( GL_DEPTH_TEST );
		glDisable( GL_SCISSOR_TEST );
		glDisable( GL_CULL_FACE );
		glColorMask( GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE );
		glBindBuffer( GL_PIXEL_PACK_BUFFER, 0 );
		glBindBuffer( GL_PIXEL_UNPACK_BUFFER, 0 );
		//Row lengths and skips to 0. The alignments are left: nothing here
		//uploads pixels, and the one allocation passes no data.
		for( int i = 2; i < kStores; ++i )
			glPixelStorei( kStore[ i ], 0 );
	}

	~HostGLState()
	{
		if( !restoreOnExit )
			return;
		glBindFramebuffer( GL_DRAW_FRAMEBUFFER, static_cast< GLuint >( drawFramebuffer ) );
		glBindFramebuffer( GL_READ_FRAMEBUFFER, static_cast< GLuint >( readFramebuffer ) );
		glViewport( viewport[ 0 ], viewport[ 1 ], viewport[ 2 ], viewport[ 3 ] );
		glClearColor( clearColour[ 0 ], clearColour[ 1 ], clearColour[ 2 ], clearColour[ 3 ] );
		glColorMask( colourMask[ 0 ], colourMask[ 1 ], colourMask[ 2 ], colourMask[ 3 ] );
		enable( GL_BLEND, blend );
		enable( GL_DEPTH_TEST, depthTest );
		enable( GL_SCISSOR_TEST, scissorTest );
		enable( GL_CULL_FACE, cullFace );
		glUseProgram( static_cast< GLuint >( program ) );
		glBindVertexArray( static_cast< GLuint >( vertexArray ) );
		glBindBuffer( GL_ARRAY_BUFFER, static_cast< GLuint >( arrayBuffer ) );
		for( int unit = kUnits - 1; unit >= 0; --unit )
		{
			glActiveTexture( static_cast< GLenum >( GL_TEXTURE0 + unit ) );
			glBindTexture( GL_TEXTURE_2D, static_cast< GLuint >( texture2D[ unit ] ) );
		}
		glActiveTexture( static_cast< GLenum >( activeTexture ) );
		glBindBuffer( GL_PIXEL_PACK_BUFFER, static_cast< GLuint >( packBuffer ) );
		glBindBuffer( GL_PIXEL_UNPACK_BUFFER, static_cast< GLuint >( unpackBuffer ) );
		for( int i = 0; i < kStores; ++i )
			glPixelStorei( kStore[ i ], store[ i ] );
	}

	/// The viewport the host handed over, read before anything changed it.
	const GLint* Viewport() const
	{
		return viewport;
	}

	HostGLState( const HostGLState& )            = delete;
	HostGLState& operator=( const HostGLState& ) = delete;

private:
	static void enable( GLenum cap, GLboolean on )
	{
		if( on )
			glEnable( cap );
		else
			glDisable( cap );
	}

	/// The units the passes bind: the host's picture and the linear buffer.
	static constexpr int kUnits = 2;
	/// The pixel-store state an allocation depends on.
	/// The two alignments first: they are not changed on the way in.
	static constexpr int kStores                = 8;
	static constexpr GLenum kStore[ kStores ] = {
		GL_PACK_ALIGNMENT,   GL_UNPACK_ALIGNMENT,
		GL_PACK_ROW_LENGTH,  GL_PACK_SKIP_ROWS,   GL_PACK_SKIP_PIXELS,
		GL_UNPACK_ROW_LENGTH, GL_UNPACK_SKIP_ROWS, GL_UNPACK_SKIP_PIXELS,
	};

	bool restoreOnExit;
	GLint drawFramebuffer     = 0;
	GLint readFramebuffer     = 0;
	GLint viewport[ 4 ]       = {};
	GLfloat clearColour[ 4 ]  = {};
	GLboolean colourMask[ 4 ] = { GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE };
	GLboolean blend           = GL_FALSE;
	GLboolean depthTest       = GL_FALSE;
	GLboolean scissorTest     = GL_FALSE;
	GLboolean cullFace        = GL_FALSE;
	GLint program             = 0;
	GLint vertexArray         = 0;
	GLint arrayBuffer         = 0;
	GLint activeTexture       = GL_TEXTURE0;
	GLint texture2D[ kUnits ] = {};
	GLint packBuffer          = 0;
	GLint unpackBuffer        = 0;
	GLint store[ kStores ]    = {};
};

} // namespace ccu
