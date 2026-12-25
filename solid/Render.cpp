// SPDX-License-Identifier: AGPL-3.0-or-later
#include <juce_opengl/juce_opengl.h>
#include "Render.h"
#include <cstddef>
#include <map>

using namespace juce::gl;

namespace solid
{
// ------------------------------------------------------------------ what runs on the graphics card
namespace
{
const char* const kHead = "#version 150\n";

// light: a workshop in the evening. A wide soft lamp above, a cold window on the right, something warm far to the left, a sun of a lamp that
// throws the shadows, and everything on the bench that glows is a lamp of its own
const char* const kLight = R"(
uniform vec3 uEye, uSun; uniform mat4 uDarkMat; uniform sampler2DShadow uDark; uniform int uLamps; uniform vec3 uLampAt[24]; uniform vec3 uLampCol[24]; uniform float uTime;
float boxLight (vec3 d, vec3 a, vec3 up, vec2 size, float soft)
{
    float f = dot (d, a); if (f <= 0.02) return 0.0; vec3 t = normalize (cross (up, a)), b = cross (a, t); vec2 q = abs (vec2 (dot (d, t), dot (d, b)) / f); vec2 e = smoothstep (size + soft, size - soft * 0.6, q); return e.x * e.y;
}
vec3 studio (vec3 d, float r)
{
    float up = d.y * 0.5 + 0.5; vec3 c = mix (vec3 (0.105, 0.110, 0.125) * (0.55 + 0.45 * up), vec3 (0.200, 0.105, 0.066), smoothstep (0.06, -0.22, d.y)); float s = 0.04 + r * 0.9, even = 1.0 / (1.0 + r * 2.6);
    c += vec3 (1.00, 0.93, 0.82) * 2.9 * even * boxLight (d, normalize (vec3 (-0.35, 0.90, -0.25)), vec3 (0, 0, 1), vec2 (0.75, 0.32), s);
    c += vec3 (0.50, 0.72, 1.00) * 1.5 * even * boxLight (d, normalize (vec3 (0.88, 0.42, -0.30)), vec3 (0, 1, 0), vec2 (0.30, 0.55), s);
    c += vec3 (1.00, 0.60, 0.35) * 0.8 * even * boxLight (d, normalize (vec3 (-0.90, 0.30, 0.40)), vec3 (0, 1, 0), vec2 (0.22, 0.8), s); return c;
}
float sunlit (vec3 p, vec3 n)
{
    vec4 q = uDarkMat * vec4 (p + n * 0.10, 1.0); vec3 s = q.xyz * 0.5 + 0.5; if (s.x < 0.0 || s.y < 0.0 || s.x > 1.0 || s.y > 1.0 || s.z > 1.0) return 1.0; s.z -= 0.0006; float sum = 0.0; vec2 px = 1.5 / vec2 (textureSize (uDark, 0));
    for (int i = -2; i <= 2; ++i) for (int j = -2; j <= 2; ++j) sum += texture (uDark, vec3 (s.xy + vec2 (i, j) * px, s.z)); return sum / 25.0;
}
vec3 lit (vec3 p, vec3 n, vec3 paint, float metal, float rough, float open)
{
    vec3 v = normalize (uEye - p), r = reflect (-v, n); float sh = sunlit (p, n), nv = max (dot (n, v), 0.0), sun = max (dot (n, uSun), 0.0) * sh; vec3 f0 = mix (vec3 (0.04), paint, metal), f = f0 + (max (vec3 (1.0 - rough), f0) - f0) * pow (1.0 - nv, 5.0);
    vec3 soft = mix (vec3 (0.120, 0.095, 0.080), vec3 (0.250, 0.255, 0.280), 0.5 + 0.5 * n.y) * open + vec3 (1.0, 0.93, 0.82) * 1.35 * sun, shine = studio (r, rough) * mix (0.30, 1.0, open) * (0.45 + 0.55 * sh);
    vec3 h = normalize (uSun + v); float a = max (rough * rough, 0.012), nh = max (dot (n, h), 0.0), k = nh * nh * (a * a - 1.0) + 1.0; shine += vec3 (1.0, 0.95, 0.86) * min (a * a / (3.1416 * k * k) * 0.25, 7.0) * sun;
    for (int i = 0; i < uLamps; ++i) { vec3 to = uLampAt[i] - p; float d2 = dot (to, to); vec3 l = to / sqrt (d2 + 1e-4); float g = 1.0 / (1.5 + 0.55 * d2); soft += uLampCol[i] * g * max (dot (n, l) * 0.8 + 0.2, 0.0); shine += uLampCol[i] * g * 1.6 * pow (max (dot (r, l), 0.0), mix (40.0, 3.0, rough)); }
    return paint * (1.0 - metal) * soft + shine * f;
}
)";

const char* const kSolidV = R"(
in vec3 aAt, aN; in vec4 iX, iY, iZ, iPaint, iStuff;      // iX to iZ: rows of the way from here to there
uniform mat4 uView; out vec3 P, N; flat out vec4 Paint, Stuff;
void main()
{
    vec4 q = vec4 (aAt, 1.0); P = vec3 (dot (iX, q), dot (iY, q), dot (iZ, q)); vec3 a = vec3 (iX.x, iY.x, iZ.x), b = vec3 (iX.y, iY.y, iZ.y), c = vec3 (iX.z, iY.z, iZ.z); N = a * aN.x / dot (a, a) + b * aN.y / dot (b, b) + c * aN.z / dot (c, c); Paint = iPaint; Stuff = iStuff; gl_Position = uView * vec4 (P, 1.0);
}
)";
const char* const kSolidF = R"(
in vec3 P, N; flat in vec4 Paint, Stuff; out vec4 Out;      // Paint: colour and glow. Stuff: metal, rough, hot
void main()
{
    vec3 n = normalize (N), v = normalize (uEye - P); if (dot (n, v) < 0.0) n = -n; vec3 c = lit (P, n, Paint.rgb, Stuff.x, clamp (Stuff.y, 0.05, 1.0), 1.0) + Paint.rgb * Paint.a; float rim = pow (1.0 - max (dot (n, v), 0.0), 2.5); c += vec3 (1.0, 0.68, 0.24) * Stuff.z * (0.05 + rim * 0.95); Out = vec4 (c, 1.0);
}
)";
const char* const kStrandV = R"(
in vec3 aAt, aN, aPaint, aStuff; uniform mat4 uView; uniform sampler2D uLive; out vec3 P, N; flat out vec3 Paint, Stuff; flat out vec4 Live;
void main() { P = aAt; N = aN; Paint = aPaint; Stuff = aStuff; Live = aStuff.z < 0.0 ? vec4 (0.0) : texelFetch (uLive, ivec2 (int (aStuff.z + 0.5), 0), 0); gl_Position = uView * vec4 (P, 1.0); }
)";
const char* const kStrandF = R"(
in vec3 P, N; flat in vec3 Paint, Stuff; flat in vec4 Live; out vec4 Out;
void main()
{
    vec3 n = normalize (N), v = normalize (uEye - P); if (dot (n, v) < 0.0) n = -n; vec3 c = lit (P, n, Paint, Stuff.x, Stuff.y, 1.0); float nv = max (dot (n, v), 0.0); c += Live.rgb * (0.35 + 0.65 * nv) + vec3 (1.0, 0.68, 0.24) * Live.a * (0.10 + 0.9 * pow (1.0 - nv, 1.5)); Out = vec4 (c, 1.0);
}
)";
const char* const kNothingF = "void main() {}\n";

// the copper it is all soldered onto, on a cutting mat, on a dark bench
const char* const kGroundV = "uniform mat4 uView; uniform vec3 uFrom, uAlong, uDown; out vec3 P; void main() { vec2 q = vec2 (gl_VertexID & 1, gl_VertexID >> 1); P = uFrom + uAlong * q.x + uDown * q.y; gl_Position = uView * vec4 (P, 1.0); }\n";
const char* const kGroundF = R"(
in vec3 P; out vec4 Out; uniform sampler2D uBoard; uniform vec2 uHalf; uniform int uWhat; uniform vec3 uN;      // uWhat: 0 copper, 1 the edge of the board, 2 the mat
float grain (vec2 p) { return fract (sin (dot (p, vec2 (12.9898, 78.233))) * 43758.5453); }
float cloud (vec2 p) { vec2 i = floor (p), f = fract (p); f = f * f * (3.0 - 2.0 * f); return mix (mix (grain (i), grain (i + vec2 (1, 0)), f.x), mix (grain (i + vec2 (0, 1)), grain (i + vec2 (1, 1)), f.x), f.y); }
float clouds (vec2 p) { return 0.5 * cloud (p) + 0.3 * cloud (p * 2.7 + 9.0) + 0.2 * cloud (p * 6.1 + 31.0); }
void main()
{
    if (uWhat == 1) { Out = vec4 (lit (P, uN, P.y > -0.10 ? vec3 (0.80, 0.40, 0.26) : vec3 (0.40, 0.42, 0.20), P.y > -0.10 ? 1.0 : 0.0, 0.5, 0.8), 1.0); return; }
    if (uWhat == 2)
    {
        vec2 g = abs (fract (P.xz / 5.0 + 0.5) - 0.5) * 5.0, w = fwidth (P.xz) * 0.8 + 0.05; float line = max (1.0 - smoothstep (0.0, w.x, g.x), 1.0 - smoothstep (0.0, w.y, g.y)) * (0.05 / max (0.05, min (w.x, 0.6))); vec2 o = max (abs (P.xz) - uHalf, 0.0); float near = 1.0 - 0.75 * exp (-dot (o, o) * 0.10); vec2 m = abs (P.xz) - uHalf - 14.0; float on = 1.0 - smoothstep (0.0, 0.3, max (m.x, m.y));
        vec3 paint = mix (vec3 (0.030, 0.024, 0.020), mix (vec3 (0.010, 0.060, 0.050), vec3 (0.10, 0.26, 0.21), line) * (0.9 + 0.2 * clouds (P.xz * 0.6)), on); vec3 c = lit (P, vec3 (0, 1, 0), paint, 0.0, 0.72, near); float far = length (P.xz / vec2 (150.0, 110.0)); Out = vec4 (c * exp (-far * far), 1.0); return;
    }
    vec2 uv = P.xz / (2.0 * uHalf) + 0.5; vec4 t = texture (uBoard, uv); float px = length (fwidth (P.xz)), old = smoothstep (0.40, 0.78, clouds (P.xz * 0.055 + 3.0)), fine = clouds (P.xz * 1.9 + 40.0), spots = smoothstep (0.70, 0.88, clouds (P.xz * 0.36 + 17.0)), hair = (cloud (P.xz * vec2 (0.9, 42.0)) - 0.5) / (1.0 + px * 30.0);
    vec3 paint = mix (vec3 (0.88, 0.40, 0.250), vec3 (0.50, 0.165, 0.110), old * 0.8); paint = mix (paint, vec3 (0.27, 0.105, 0.095), spots * 0.5); float rough = 0.27 + 0.13 * old + 0.10 * (fine - 0.5) + 0.12 * spots + 0.05 * hair, metal = 1.0;
    paint = mix (paint, vec3 (0.10, 0.045, 0.02), t.b * 0.65); rough = mix (rough, 0.22, t.b * 0.6); vec3 n = normalize (vec3 ((clouds (P.xz * 0.23 + 5.0) - 0.5) * 0.07, 1.0, (clouds (P.zx * 0.21 + 60.0) - 0.5) * 0.07 + hair * 0.05));
    float edge = min (uHalf.x - abs (P.x), uHalf.y - abs (P.z)); paint *= mix (0.75, 1.0, smoothstep (0.0, 1.5, edge)); float open = 1.0 - 0.80 * t.g; vec3 c = lit (P, n, paint, metal, rough, open); c *= mix (1.0, 0.62, t.g) / (1.0 + 1.1 * dot (c, vec3 (0.5, 0.35, 0.15))); c = c * 0.62 + paint * vec3 (0.150, 0.135, 0.130) * open; vec3 print = lit (P, vec3 (0, 1, 0), vec3 (0.95, 0.90, 0.78), 0.0, 0.6, 0.4 + 0.6 * open); c = mix (c, print, t.r * 0.93); Out = vec4 (c, 1.0);
}
)";

// ink on a part
const char* const kPrintV = "in vec3 aAt, aN; in vec2 aUv; in vec4 iX, iY, iZ, iPaint, iStuff; uniform mat4 uView; uniform vec2 uCells; out vec3 P, N; out vec2 Uv; flat out vec4 Paint; void main() { vec4 q = vec4 (aAt, 1.0); P = vec3 (dot (iX, q), dot (iY, q), dot (iZ, q)); N = vec3 (dot (iX.xyz, aN), dot (iY.xyz, aN), dot (iZ.xyz, aN)); Uv = (vec2 (mod (iStuff.x, uCells.x), floor (iStuff.x / uCells.x)) + aUv) / uCells; Paint = iPaint; vec4 at = uView * vec4 (P, 1.0); at.z -= 0.0004 * at.w; gl_Position = at; }\n";
const char* const kPrintF = "in vec3 P, N; in vec2 Uv; flat in vec4 Paint; out vec4 Out; uniform sampler2D uLabels; void main() { vec3 n = normalize (N); if (dot (n, uEye - P) <= 0.0) discard; float a = texture (uLabels, Uv).r * Paint.a; Out = vec4 (lit (P, n, Paint.rgb, 0.0, 0.55, 1.0) * a, a); }\n";

// glass: mostly what it mirrors, a little of its own colour, and whatever shines inside
const char* const kGlassF = R"(
in vec3 P, N; flat in vec4 Paint, Stuff; out vec4 Out;      // Stuff: how solid, rough, hot
void main()
{
    vec3 n = normalize (N), v = normalize (uEye - P); if (dot (n, v) < 0.0) n = -n; float nv = max (dot (n, v), 0.0), f = 0.04 + 0.86 * pow (1.0 - nv, 4.0), thick = clamp (Stuff.x * (1.0 + 1.2 * (1.0 - nv)), 0.0, 1.0); vec3 r = reflect (-v, n), c = studio (r, Stuff.y) * f; vec3 h = normalize (uSun + v); c += vec3 (1.0, 0.95, 0.86) * pow (max (dot (n, h), 0.0), 380.0) * 5.0 * sunlit (P, n);
    for (int i = 0; i < uLamps; ++i) { vec3 to = uLampAt[i] - P; float d2 = dot (to, to); c += uLampCol[i] * 0.05 / (1.5 + 0.55 * d2) * (0.3 + 2.0 * pow (1.0 - nv, 3.0)); }
    c += lit (P, n, Paint.rgb, 0.0, max (Stuff.y, 0.2), 1.0) * thick + Paint.rgb * Paint.a + vec3 (1.0, 0.68, 0.24) * Stuff.z * (0.04 + 0.8 * pow (1.0 - nv, 2.0)); Out = vec4 (c, clamp (thick + f * 0.5, 0.0, 1.0));
}
)";
const char* const kHaloV = "in vec4 iAt, iPaint; uniform mat4 uView; uniform vec3 uRight, uUp, uEye; out vec2 Q; flat out vec3 Paint; void main() { Q = vec2 (gl_VertexID & 1, gl_VertexID >> 1) * 2.0 - 1.0; vec3 p = iAt.xyz + (uRight * Q.x + uUp * Q.y) * iAt.w; p += normalize (uEye - p) * min (iAt.w * 0.5, 1.2); Paint = iPaint.rgb; gl_Position = uView * vec4 (p, 1.0); }\n";
const char* const kHaloF = "in vec2 Q; flat in vec3 Paint; out vec4 Out; void main() { float d = dot (Q, Q), a = max (0.0, 1.0 - d); a = a * a * (0.35 + 0.65 * exp (-d * 5.0)); Out = vec4 (Paint * a, 0.0); }\n";

// afterwards: what is too bright spills over, then all of it is brought down to what a screen can show
const char* const kFullV = "out vec2 Uv; void main() { Uv = vec2 (gl_VertexID & 1, gl_VertexID >> 1) * 2.0; gl_Position = vec4 (Uv * 2.0 - 1.0, 0.0, 1.0); }\n";
const char* const kDownF = "in vec2 Uv; out vec4 Out; uniform sampler2D uIn; uniform float uFirst; void main() { vec2 p = 0.5 / vec2 (textureSize (uIn, 0)); vec3 c = vec3 (0.0); for (int i = -1; i <= 1; i += 2) for (int j = -1; j <= 1; j += 2) c += min (texture (uIn, Uv + p * 2.0 * vec2 (i, j)).rgb, vec3 (24.0)); c = c * 0.125 + min (texture (uIn, Uv).rgb, vec3 (24.0)) * 0.5; if (uFirst > 0.5) { float m = max (c.r, max (c.g, c.b)); c *= smoothstep (0.80, 2.2, m); } Out = vec4 (c, 1.0); }\n";
const char* const kUpF = "in vec2 Uv; out vec4 Out; uniform sampler2D uIn; uniform float uMuch; void main() { vec2 p = 1.0 / vec2 (textureSize (uIn, 0)); vec3 c = texture (uIn, Uv).rgb * 4.0; for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) if (i != 0 || j != 0) c += texture (uIn, Uv + p * vec2 (i, j)).rgb * (i == 0 || j == 0 ? 2.0 : 1.0); Out = vec4 (c / 16.0 * uMuch, 1.0); }\n";
const char* const kLastF = R"(
in vec2 Uv; out vec4 Out; uniform sampler2D uIn, uSpill; uniform float uTime;
vec3 film (vec3 x) { return clamp ((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }
void main()
{
    vec3 c = texture (uIn, Uv).rgb + texture (uSpill, Uv).rgb * 0.45; vec2 q = Uv - 0.5; c *= 1.0 - dot (q, q) * 0.45; c = film (c * 1.0); c = pow (c, vec3 (1.0 / 2.2)); float g = fract (sin (dot (gl_FragCoord.xy + fract (uTime) * 17.0, vec2 (12.9898, 78.233))) * 43758.5453); Out = vec4 (c + (g - 0.5) / 200.0, 1.0);
}
)";
struct Placed { float x[4], y[4], z[4], paint[4], stuff[4]; };       // one of them, somewhere
}

// ------------------------------------------------------------------ the renderer
struct Renderer::Inside
{
    struct Program { GLuint id = 0; std::map<std::string, GLint> places; GLint operator() (const char* n) { const auto it = places.find (n); if (it != places.end()) return it->second; return places[n] = glGetUniformLocation (id, n); } };
    Program solid, solidDark, strand, strandDark, ground, print, glass, halo, down, up, last;
    struct Span { int first = 0, count = 0, piece = 0; Kind kind {}; }; std::vector<Span> spans; std::array<std::pair<int, int>, kKinds> of {};      // of: which pieces a shape has
    GLuint empty = 0, meshVao = 0, meshVbo = 0, bitVbo = 0, strandVao = 0, strandVbo = 0, looseVao = 0, looseVbo = 0, haloVao = 0, haloVbo = 0, live = 0, board = 0, labels = 0, dark = 0, darkFbo = 0; int strandsId = 0, strandCount = 0, boardId = 0, labelsId = 0;
    int w = 0, h = 0, samples = 0; GLuint fbo = 0, colour = 0, depth = 0, flatFbo = 0, flat = 0; struct Step { GLuint fbo = 0, tex = 0; int w = 0, h = 0; }; std::vector<Step> steps; static constexpr int kDarkWide = 4096, kDarkHigh = 2560;
    std::vector<GLuint> buffers, vaos; std::vector<std::vector<Placed>> placed;

    GLuint buffer() { GLuint b = 0; glGenBuffers (1, &b); buffers.push_back (b); return b; } GLuint vao() { GLuint v = 0; glGenVertexArrays (1, &v); vaos.push_back (v); return v; }
    static GLuint picture (GLint inside, int wide, int high, GLenum format, GLenum type, GLint filter) { GLuint t = 0; glGenTextures (1, &t); glBindTexture (GL_TEXTURE_2D, t); glTexImage2D (GL_TEXTURE_2D, 0, inside, wide, high, 0, format, type, nullptr); for (GLenum e : { GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER }) glTexParameteri (GL_TEXTURE_2D, e, filter); for (GLenum e : { GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T }) glTexParameteri (GL_TEXTURE_2D, e, GL_CLAMP_TO_EDGE); return t; }
    static void load (GLuint& t, int& id, const Picture* p)
    {
        if (p == nullptr || p->id == id || p->data.empty()) return; id = p->id; if (! t) glGenTextures (1, &t); glBindTexture (GL_TEXTURE_2D, t); glPixelStorei (GL_UNPACK_ALIGNMENT, 1); const bool one = p->channels == 1; glTexImage2D (GL_TEXTURE_2D, 0, one ? GL_R8 : GL_RGBA8, p->wide, p->high, 0, one ? GL_RED : GL_RGBA, GL_UNSIGNED_BYTE, p->data.data()); glPixelStorei (GL_UNPACK_ALIGNMENT, 4); glGenerateMipmap (GL_TEXTURE_2D);
        glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); for (GLenum e : { GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T }) glTexParameteri (GL_TEXTURE_2D, e, GL_CLAMP_TO_EDGE); while (glGetError() != GL_NO_ERROR) {} glTexParameterf (GL_TEXTURE_2D, (GLenum) 0x84FE, 8.f); while (glGetError() != GL_NO_ERROR) {}      // sharper from the side, where the card can
    }
    bool make (Program& p, const char* v, const std::string& f, std::initializer_list<const char*> attributes, std::string& trouble)
    {
        const auto one = [&] (GLenum kind, const std::string& text) -> GLuint { const GLuint s = glCreateShader (kind); const std::string whole = kHead + text; const char* c = whole.c_str(); glShaderSource (s, 1, &c, nullptr); glCompileShader (s); GLint ok = 0; glGetShaderiv (s, GL_COMPILE_STATUS, &ok); if (! ok) { char log[2000] {}; glGetShaderInfoLog (s, 1999, nullptr, log); trouble = std::string ("A shader didn't compile: ") + log; glDeleteShader (s); return 0; } return s; };
        const GLuint a = one (GL_VERTEX_SHADER, v), b = a ? one (GL_FRAGMENT_SHADER, f) : 0; if (! a || ! b) { if (a) glDeleteShader (a); return false; } p.id = glCreateProgram(); glAttachShader (p.id, a); glAttachShader (p.id, b); GLuint i = 0; for (auto* n : attributes) glBindAttribLocation (p.id, i++, n); glBindFragDataLocation (p.id, 0, "Out"); glLinkProgram (p.id); glDeleteShader (a); glDeleteShader (b); GLint ok = 0; glGetProgramiv (p.id, GL_LINK_STATUS, &ok); if (! ok) { char log[2000] {}; glGetProgramInfoLog (p.id, 1999, nullptr, log); trouble = std::string ("Shaders didn't fit together: ") + log; return false; } return true;
    }

    bool start (std::string& trouble)
    {
        GLint major = 0, minor = 0; glGetIntegerv (GL_MAJOR_VERSION, &major); glGetIntegerv (GL_MINOR_VERSION, &minor); while (glGetError() != GL_NO_ERROR) {} if (major * 10 + minor < 32) { trouble = major > 0 ? "The graphics card offers OpenGL " + std::to_string (major) + "." + std::to_string (minor) + ", and this needs 3.2" : "The graphics card only offers an old OpenGL, and this needs 3.2"; return false; }
        const std::string light = kLight; const auto meshIn = { "aAt", "aN", "aUv", "iX", "iY", "iZ", "iPaint", "iStuff" }; const auto strandIn = { "aAt", "aN", "aPaint", "aStuff" };
        if (! make (solid, kSolidV, light + kSolidF, meshIn, trouble) || ! make (solidDark, kSolidV, kNothingF, meshIn, trouble) || ! make (strand, kStrandV, light + kStrandF, strandIn, trouble) || ! make (strandDark, kStrandV, kNothingF, strandIn, trouble) || ! make (ground, kGroundV, light + kGroundF, {}, trouble) || ! make (print, kPrintV, light + kPrintF, meshIn, trouble)
            || ! make (glass, kSolidV, light + kGlassF, meshIn, trouble) || ! make (halo, kHaloV, kHaloF, { "iAt", "iPaint" }, trouble) || ! make (down, kFullV, kDownF, {}, trouble) || ! make (up, kFullV, kUpF, {}, trouble) || ! make (last, kFullV, kLastF, {}, trouble)) return false;
        std::vector<Corner> all; for (int k = 0; k < kKinds; ++k) { const auto& s = shape ((Kind) k); of[(size_t) k] = { (int) spans.size(), (int) s.pieces.size() }; for (size_t i = 0; i < s.pieces.size(); ++i) { spans.push_back ({ (int) all.size(), (int) s.pieces[i].corners.size(), (int) i, (Kind) k }); all.insert (all.end(), s.pieces[i].corners.begin(), s.pieces[i].corners.end()); } } placed.resize (spans.size());
        empty = vao(); meshVao = vao(); meshVbo = buffer(); bitVbo = buffer(); glBindVertexArray (meshVao); glBindBuffer (GL_ARRAY_BUFFER, meshVbo); glBufferData (GL_ARRAY_BUFFER, (GLsizeiptr) (all.size() * sizeof (Corner)), all.data(), GL_STATIC_DRAW);
        const auto corner = [] (GLuint i, int n, size_t at) { glEnableVertexAttribArray (i); glVertexAttribPointer (i, n, GL_FLOAT, GL_FALSE, sizeof (Corner), (void*) at); }; corner (0, 3, 0); corner (1, 3, 12); corner (2, 2, 24); for (GLuint i = 3; i < 8; ++i) { glEnableVertexAttribArray (i); glVertexAttribDivisor (i, 1); }
        for (const auto& [v, b] : { std::pair<GLuint*, GLuint*> { &strandVao, &strandVbo }, { &looseVao, &looseVbo } }) { *v = vao(); *b = buffer(); glBindVertexArray (*v); glBindBuffer (GL_ARRAY_BUFFER, *b); for (GLuint i = 0; i < 4; ++i) { glEnableVertexAttribArray (i); glVertexAttribPointer (i, 3, GL_FLOAT, GL_FALSE, sizeof (Strand), (void*) (size_t) (i * 12)); } }
        haloVao = vao(); haloVbo = buffer(); glBindVertexArray (haloVao); glBindBuffer (GL_ARRAY_BUFFER, haloVbo); for (GLuint i = 0; i < 2; ++i) { glEnableVertexAttribArray (i); glVertexAttribPointer (i, 4, GL_FLOAT, GL_FALSE, 32, (void*) (size_t) (i * 16)); glVertexAttribDivisor (i, 1); } glBindVertexArray (0);
        live = picture (GL_RGBA32F, kLive, 1, GL_RGBA, GL_FLOAT, GL_NEAREST);
        dark = picture (GL_DEPTH_COMPONENT24, kDarkWide, kDarkHigh, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_LINEAR); glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE); glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL); GLint was = 0; glGetIntegerv (GL_DRAW_FRAMEBUFFER_BINDING, &was); glGenFramebuffers (1, &darkFbo); glBindFramebuffer (GL_FRAMEBUFFER, darkFbo); glFramebufferTexture2D (GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, dark, 0); glDrawBuffer (GL_NONE); glReadBuffer (GL_NONE); const bool ok = glCheckFramebufferStatus (GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE; glBindFramebuffer (GL_FRAMEBUFFER, (GLuint) was); glBindTexture (GL_TEXTURE_2D, 0); if (! ok) trouble = "The graphics card can't make the shadows"; return ok;
    }

    void dropSize() { for (auto* f : { &fbo, &flatFbo }) if (*f) { glDeleteFramebuffers (1, f); *f = 0; } for (auto* r : { &colour, &depth }) if (*r) { glDeleteRenderbuffers (1, r); *r = 0; } if (flat) { glDeleteTextures (1, &flat); flat = 0; } for (auto& s : steps) { glDeleteFramebuffers (1, &s.fbo); glDeleteTextures (1, &s.tex); } steps.clear(); }
    bool sizeTo (int wide, int high, std::string& trouble)
    {
        if (wide == w && high == h && fbo) return true; dropSize(); w = wide; h = high; GLint most = 1; glGetIntegerv (GL_MAX_SAMPLES, &most); samples = std::min (most, (double) wide * high > 9e6 ? 2 : 4);
        glGenFramebuffers (1, &fbo); glBindFramebuffer (GL_FRAMEBUFFER, fbo); glGenRenderbuffers (1, &colour); glBindRenderbuffer (GL_RENDERBUFFER, colour); glRenderbufferStorageMultisample (GL_RENDERBUFFER, samples, GL_RGBA16F, w, h); glFramebufferRenderbuffer (GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, colour); glGenRenderbuffers (1, &depth); glBindRenderbuffer (GL_RENDERBUFFER, depth); glRenderbufferStorageMultisample (GL_RENDERBUFFER, samples, GL_DEPTH_COMPONENT24, w, h); glFramebufferRenderbuffer (GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth); bool ok = glCheckFramebufferStatus (GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        const auto target = [&] (GLuint& f, GLuint& t, int a, int b) { t = picture (GL_RGBA16F, a, b, GL_RGBA, GL_FLOAT, GL_LINEAR); glGenFramebuffers (1, &f); glBindFramebuffer (GL_FRAMEBUFFER, f); glFramebufferTexture2D (GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0); ok = ok && glCheckFramebufferStatus (GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE; };
        target (flatFbo, flat, w, h); int a = w, b = h; for (int i = 0; i < 6 && std::min (a, b) > 8; ++i) { a = std::max (1, a / 2); b = std::max (1, b / 2); Step s; s.w = a; s.h = b; target (s.fbo, s.tex, a, b); steps.push_back (s); } if (! ok) trouble = "The graphics card can't draw a picture of this size"; return ok;
    }

    // every piece of every thing, sorted by what it is made of. Glass is kept for later, the furthest first
    struct Pane { float away; int span; Placed at; }; std::vector<Pane> panes;
    void gather (const Frame& f)
    {
        for (auto& p : placed) p.clear(); panes.clear();
        for (const auto& t : f.things)
        {
            const auto [first, count] = of[(size_t) t.kind]; const auto& s = shape (t.kind);
            for (int i = 0; i < count; ++i)
            {
                const auto& piece = s.pieces[(size_t) i]; const auto& fin = piece.finish; const V3 c = (t.chosen >> piece.tint) & 1u ? t.tint[(size_t) piece.tint] : fin.colour; const bool see = fin.solid < 1 || t.clear < 1; const float shine = piece.tint == kGlow ? t.glow : see && fin.solid > 0.5f ? t.glow * 0.10f : 0;
                Placed p { { t.x.x, t.y.x, t.z.x, t.at.x }, { t.x.y, t.y.y, t.z.y, t.at.y }, { t.x.z, t.y.z, t.z.z, t.at.z }, { c.x, c.y, c.z, shine }, { fin.metal, fin.rough, t.hot, 0 } }; if (! see) { placed[(size_t) (first + i)].push_back (p); continue; } p.stuff[0] = fin.solid * t.clear; panes.push_back ({ length (t.at - f.eye), first + i, p });
            }
        }
        std::stable_sort (panes.begin(), panes.end(), [] (const Pane& a, const Pane& b) { return a.away > b.away; });
    }
    void bits (size_t first) const { for (GLuint i = 0; i < 5; ++i) glVertexAttribPointer (3 + i, 4, GL_FLOAT, GL_FALSE, sizeof (Placed), (void*) (first * sizeof (Placed) + i * 16)); }
    void solids (const std::vector<int>& from) { glBindVertexArray (meshVao); glBindBuffer (GL_ARRAY_BUFFER, bitVbo); for (size_t m = 0; m < spans.size(); ++m) { if (placed[m].empty()) continue; bits ((size_t) from[m]); glDrawArraysInstanced (GL_TRIANGLES, spans[m].first, spans[m].count, (GLsizei) placed[m].size()); } }

    float lastTime = 0;
    void finish()      // onto whatever is bound
    {
        glDisable (GL_BLEND); glViewport (0, 0, w, h); glUseProgram (last.id); glBindTexture (GL_TEXTURE_2D, flat); glUniform1i (last ("uIn"), 0); glActiveTexture (GL_TEXTURE1); glBindTexture (GL_TEXTURE_2D, steps.empty() ? flat : steps[0].tex); glUniform1i (last ("uSpill"), 1); glUniform1f (last ("uTime"), lastTime); glDrawArrays (GL_TRIANGLES, 0, 3);
    }
    static void leave (const GLint* port)      // as it was found
    {
        glViewport (port[0], port[1], port[2], port[3]); for (GLenum u : { GL_TEXTURE2, GL_TEXTURE1, GL_TEXTURE0 }) { glActiveTexture (u); glBindTexture (GL_TEXTURE_2D, 0); } glBindVertexArray (0); glUseProgram (0); glBindBuffer (GL_ARRAY_BUFFER, 0); glDepthMask (GL_TRUE); glEnable (GL_BLEND); glBlendFunc (GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    }
    void again (int wide, int high) { if (wide != w || high != h || ! flat) return; GLint port[4] {}; glGetIntegerv (GL_VIEWPORT, port); glDisable (GL_DEPTH_TEST); glDisable (GL_CULL_FACE); glDisable (GL_SCISSOR_TEST); glBindVertexArray (empty); glActiveTexture (GL_TEXTURE0); finish(); leave (port); }

    void draw (const Frame& f, int wide, int high, std::string& trouble)
    {
        GLint target = 0, port[4] {}; glGetIntegerv (GL_DRAW_FRAMEBUFFER_BINDING, &target); glGetIntegerv (GL_VIEWPORT, port); if (! sizeTo (wide, high, trouble)) { glBindFramebuffer (GL_FRAMEBUFFER, (GLuint) target); return; }
        // ---- everything the card has to know this time
        gather (f); std::vector<int> from (spans.size()); std::vector<Placed> all; for (size_t m = 0; m < spans.size(); ++m) { from[m] = (int) all.size(); all.insert (all.end(), placed[m].begin(), placed[m].end()); } const size_t panesAt = all.size(); for (const auto& p : panes) all.push_back (p.at); const size_t printsAt = all.size();
        std::array<int, 3> sheets {}; for (int i = 0; i < 3; ++i) for (const auto& p : f.prints) if (p.on == kSheet + i && ++sheets[(size_t) i] > 0) all.push_back ({ { p.x.x, p.y.x, p.z.x, p.at.x }, { p.x.y, p.y.y, p.z.y, p.at.y }, { p.x.z, p.y.z, p.z.z, p.at.z }, { p.colour.x, p.colour.y, p.colour.z, p.strength }, { (float) p.cell, 0, 0, 0 } });
        glBindBuffer (GL_ARRAY_BUFFER, bitVbo); glBufferData (GL_ARRAY_BUFFER, (GLsizeiptr) (all.size() * sizeof (Placed)), all.data(), GL_STREAM_DRAW);
        if (f.strands != nullptr && f.strandsId != strandsId) { strandsId = f.strandsId; strandCount = (int) f.strands->size(); glBindBuffer (GL_ARRAY_BUFFER, strandVbo); glBufferData (GL_ARRAY_BUFFER, (GLsizeiptr) (f.strands->size() * sizeof (Strand)), f.strands->data(), GL_STATIC_DRAW); }
        if (! f.loose.empty()) { glBindBuffer (GL_ARRAY_BUFFER, looseVbo); glBufferData (GL_ARRAY_BUFFER, (GLsizeiptr) (f.loose.size() * sizeof (Strand)), f.loose.data(), GL_STREAM_DRAW); }
        glActiveTexture (GL_TEXTURE0); load (board, boardId, f.board.get()); load (labels, labelsId, f.labels.get()); glBindTexture (GL_TEXTURE_2D, live); glTexSubImage2D (GL_TEXTURE_2D, 0, 0, 0, kLive, 1, GL_RGBA, GL_FLOAT, f.live.data());
        // ---- shadows
        const V3 sun = unit ({ -0.46f, 0.80f, 0.34f }); const M4 dark2 = M4::flat (f.wide * 1.10f + 6, f.deep * 1.08f + 12, 1, 200) * M4::look (sun * 100, {}, { 0, 0, -1 }), see = f.lens * f.view;
        glDisable (GL_BLEND); glDisable (GL_SCISSOR_TEST); glDisable (GL_STENCIL_TEST); glDisable (GL_CULL_FACE); glEnable (GL_DEPTH_TEST); glDepthMask (GL_TRUE); glDepthFunc (GL_LEQUAL); glColorMask (GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); glBindFramebuffer (GL_FRAMEBUFFER, darkFbo); glViewport (0, 0, kDarkWide, kDarkHigh); glClear (GL_DEPTH_BUFFER_BIT); glEnable (GL_POLYGON_OFFSET_FILL); glPolygonOffset (1.5f, 2.f);
        const auto wires = [&] (Program& p, const M4& m) { glUseProgram (p.id); glUniformMatrix4fv (p ("uView"), 1, GL_FALSE, m.m.data()); glActiveTexture (GL_TEXTURE0); glBindTexture (GL_TEXTURE_2D, live); glUniform1i (p ("uLive"), 0); if (strandCount > 0) { glBindVertexArray (strandVao); glDrawArrays (GL_TRIANGLES, 0, strandCount); } if (! f.loose.empty()) { glBindVertexArray (looseVao); glDrawArrays (GL_TRIANGLES, 0, (GLsizei) f.loose.size()); } };
        glUseProgram (solidDark.id); glUniformMatrix4fv (solidDark ("uView"), 1, GL_FALSE, dark2.m.data()); solids (from); wires (strandDark, dark2); glDisable (GL_POLYGON_OFFSET_FILL);
        // ---- the picture, brighter than a screen can show
        glBindFramebuffer (GL_FRAMEBUFFER, fbo); glViewport (0, 0, w, h); glClearColor (0.004f, 0.005f, 0.006f, 1); glClear (GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT); std::vector<float> lampAt, lampCol; for (const auto& l : f.lamps) if (lampAt.size() < 72) { lampAt.insert (lampAt.end(), { l.at.x, l.at.y, l.at.z }); lampCol.insert (lampCol.end(), { l.colour.x, l.colour.y, l.colour.z }); }
        const auto light = [&] (Program& p) { glUseProgram (p.id); glUniformMatrix4fv (p ("uView"), 1, GL_FALSE, see.m.data()); glUniform3f (p ("uEye"), f.eye.x, f.eye.y, f.eye.z); glUniform3f (p ("uSun"), sun.x, sun.y, sun.z); glUniformMatrix4fv (p ("uDarkMat"), 1, GL_FALSE, dark2.m.data()); glUniform1f (p ("uTime"), f.time); glUniform1i (p ("uLamps"), (GLint) lampAt.size() / 3); if (! lampAt.empty()) { glUniform3fv (p ("uLampAt"), (GLsizei) lampAt.size() / 3, lampAt.data()); glUniform3fv (p ("uLampCol"), (GLsizei) lampCol.size() / 3, lampCol.data()); } glActiveTexture (GL_TEXTURE1); glBindTexture (GL_TEXTURE_2D, dark); glUniform1i (p ("uDark"), 1); glActiveTexture (GL_TEXTURE0); };
        light (solid); solids (from); light (strand); wires (strand, see);
        light (ground); glBindVertexArray (empty); glActiveTexture (GL_TEXTURE2); glBindTexture (GL_TEXTURE_2D, board); glUniform1i (ground ("uBoard"), 2); glActiveTexture (GL_TEXTURE0); glUniform2f (ground ("uHalf"), f.wide, f.deep); const float bw = f.wide, bd = f.deep, thick = 1.1f;
        const auto slab = [&] (int what, V3 a, V3 along, V3 on, V3 n) { glUniform1i (ground ("uWhat"), what); glUniform3f (ground ("uFrom"), a.x, a.y, a.z); glUniform3f (ground ("uAlong"), along.x, along.y, along.z); glUniform3f (ground ("uDown"), on.x, on.y, on.z); glUniform3f (ground ("uN"), n.x, n.y, n.z); glDrawArrays (GL_TRIANGLE_STRIP, 0, 4); };
        slab (0, { -bw, 0, -bd }, { 2 * bw, 0, 0 }, { 0, 0, 2 * bd }, { 0, 1, 0 }); slab (1, { -bw, 0, bd }, { 2 * bw, 0, 0 }, { 0, -thick, 0 }, { 0, 0, 1 }); slab (1, { -bw, 0, -bd }, { 2 * bw, 0, 0 }, { 0, -thick, 0 }, { 0, 0, -1 }); slab (1, { -bw, 0, -bd }, { 0, 0, 2 * bd }, { 0, -thick, 0 }, { -1, 0, 0 }); slab (1, { bw, 0, -bd }, { 0, 0, 2 * bd }, { 0, -thick, 0 }, { 1, 0, 0 }); slab (2, { -400, -thick, -400 }, { 800, 0, 0 }, { 0, 0, 800 }, { 0, 1, 0 });
        // ---- ink, then glass, then light
        glEnable (GL_BLEND); glBlendFunc (GL_ONE, GL_ONE_MINUS_SRC_ALPHA); glDepthMask (GL_FALSE);
        if (! f.prints.empty() && labels) { light (print); glActiveTexture (GL_TEXTURE2); glBindTexture (GL_TEXTURE_2D, labels); glUniform1i (print ("uLabels"), 2); glActiveTexture (GL_TEXTURE0); glUniform2f (print ("uCells"), (float) f.columns, (float) f.rows); glBindVertexArray (meshVao); glBindBuffer (GL_ARRAY_BUFFER, bitVbo); size_t next = printsAt; for (int i = 0; i < 3; ++i) if (const int n = sheets[(size_t) i]; n > 0) { const auto& s = spans[(size_t) of[(size_t) (kSheet + i)].first]; bits (next); glDrawArraysInstanced (GL_TRIANGLES, s.first, s.count, n); next += (size_t) n; } }
        if (! panes.empty()) { light (glass); glBindVertexArray (meshVao); glBindBuffer (GL_ARRAY_BUFFER, bitVbo); glEnable (GL_CULL_FACE); glFrontFace (GL_CCW); for (size_t i = 0; i < panes.size(); ++i) { const auto& s = spans[(size_t) panes[i].span]; bits (panesAt + i); for (GLenum side : { GL_FRONT, GL_BACK }) { glCullFace (side); glDrawArraysInstanced (GL_TRIANGLES, s.first, s.count, 1); } } glDisable (GL_CULL_FACE); }
        if (! f.halos.empty()) { std::vector<float> d; for (const auto& q : f.halos) for (float x : { q.at.x, q.at.y, q.at.z, q.size, q.colour.x, q.colour.y, q.colour.z, 0.f }) d.push_back (x); glUseProgram (halo.id); glUniformMatrix4fv (halo ("uView"), 1, GL_FALSE, see.m.data()); glUniform3f (halo ("uRight"), f.view.at (0, 0), f.view.at (0, 1), f.view.at (0, 2)); glUniform3f (halo ("uUp"), f.view.at (1, 0), f.view.at (1, 1), f.view.at (1, 2)); glUniform3f (halo ("uEye"), f.eye.x, f.eye.y, f.eye.z); glBindVertexArray (haloVao); glBindBuffer (GL_ARRAY_BUFFER, haloVbo); glBufferData (GL_ARRAY_BUFFER, (GLsizeiptr) (d.size() * 4), d.data(), GL_STREAM_DRAW); glDrawArraysInstanced (GL_TRIANGLE_STRIP, 0, 4, (GLsizei) f.halos.size()); }
        // ---- down to a screen
        glDisable (GL_DEPTH_TEST); glDisable (GL_BLEND); glBindFramebuffer (GL_READ_FRAMEBUFFER, fbo); glBindFramebuffer (GL_DRAW_FRAMEBUFFER, flatFbo); glBlitFramebuffer (0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST); glBindVertexArray (empty); glActiveTexture (GL_TEXTURE0);
        glUseProgram (down.id); glUniform1i (down ("uIn"), 0); GLuint before = flat; for (size_t i = 0; i < steps.size(); ++i) { glBindFramebuffer (GL_FRAMEBUFFER, steps[i].fbo); glViewport (0, 0, steps[i].w, steps[i].h); glBindTexture (GL_TEXTURE_2D, before); glUniform1f (down ("uFirst"), i == 0 ? 1.f : 0.f); glDrawArrays (GL_TRIANGLES, 0, 3); before = steps[i].tex; }
        glUseProgram (up.id); glUniform1i (up ("uIn"), 0); glEnable (GL_BLEND); glBlendFunc (GL_ONE, GL_ONE); for (size_t i = steps.size(); i-- > 1;) { glBindFramebuffer (GL_FRAMEBUFFER, steps[i - 1].fbo); glViewport (0, 0, steps[i - 1].w, steps[i - 1].h); glBindTexture (GL_TEXTURE_2D, steps[i].tex); glUniform1f (up ("uMuch"), 0.75f); glDrawArrays (GL_TRIANGLES, 0, 3); }
        glBindFramebuffer (GL_FRAMEBUFFER, (GLuint) target); lastTime = f.time; finish(); leave (port); if (const GLenum e = glGetError(); e != GL_NO_ERROR && trouble.empty()) { trouble = "The graphics card complained (" + std::to_string (e) + ")"; while (glGetError() != GL_NO_ERROR) {} }
    }
    void stop()
    {
        dropSize(); w = h = 0; for (auto* t : { &live, &board, &labels, &dark }) if (*t) { glDeleteTextures (1, t); *t = 0; } if (darkFbo) { glDeleteFramebuffers (1, &darkFbo); darkFbo = 0; } if (! buffers.empty()) glDeleteBuffers ((GLsizei) buffers.size(), buffers.data()); if (! vaos.empty()) glDeleteVertexArrays ((GLsizei) vaos.size(), vaos.data()); buffers.clear(); vaos.clear(); for (auto* p : { &solid, &solidDark, &strand, &strandDark, &ground, &print, &glass, &halo, &down, &up, &last }) { if (p->id) glDeleteProgram (p->id); *p = {}; }
    }
};

Renderer::Renderer() = default;
Renderer::~Renderer() = default;
bool Renderer::start() { in = std::make_unique<Inside>(); problem.clear(); const bool ok = in->start (problem); if (! ok) { in->stop(); in.reset(); } return ok; }
void Renderer::draw (const Frame& f, int wide, int high) { if (in != nullptr && wide > 8 && high > 8) in->draw (f, wide, high, problem); }
void Renderer::again (int wide, int high) { if (in != nullptr) in->again (wide, high); }
std::vector<std::uint8_t> Renderer::copy (int wide, int high)
{
    std::vector<std::uint8_t> out ((size_t) std::max (0, wide * high * 4)); if (in == nullptr || out.empty()) return out; GLint target = 0; glGetIntegerv (GL_DRAW_FRAMEBUFFER_BINDING, &target); GLuint sheet = 0, f = 0; glGenRenderbuffers (1, &sheet); glBindRenderbuffer (GL_RENDERBUFFER, sheet); glRenderbufferStorage (GL_RENDERBUFFER, GL_RGBA8, wide, high); glGenFramebuffers (1, &f); glBindFramebuffer (GL_FRAMEBUFFER, f); glFramebufferRenderbuffer (GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, sheet);
    if (glCheckFramebufferStatus (GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) { in->again (wide, high); glPixelStorei (GL_PACK_ALIGNMENT, 1); glReadPixels (0, 0, wide, high, GL_RGBA, GL_UNSIGNED_BYTE, out.data()); } glBindFramebuffer (GL_FRAMEBUFFER, (GLuint) target); glDeleteFramebuffers (1, &f); glDeleteRenderbuffers (1, &sheet); return out;
}
void Renderer::stop() { if (in != nullptr) { in->stop(); in.reset(); } }
} // namespace solid
