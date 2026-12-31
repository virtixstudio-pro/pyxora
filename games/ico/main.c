// 3D icosahedron demo for GPX VM
// Perspective projection + rotation + flat-shaded lighting + painter's algorithm
// Uses syscall 12 (triangle) for all rendering.
#include "gpxlib.h"

// ============ SIN/COS TABLE (8.8 fixed point) ============
static const short sintab[91] = {
    0,   4,   9,  13,  18,  22,  27,  31,  36,  40,
   44,  49,  53,  57,  62,  66,  70,  74,  79,  83,
   87,  91,  95,  99, 103, 107, 111, 115, 119, 123,
  127, 131, 135, 138, 142, 146, 149, 153, 156, 160,
  163, 167, 170, 173, 177, 180, 183, 186, 189, 192,
  195, 198, 201, 204, 207, 210, 212, 215, 217, 220,
  222, 225, 227, 229, 231, 234, 236, 238, 240, 241,
  243, 245, 246, 248, 249, 251, 252, 253, 254, 255,
  255, 256, 256, 256, 256, 256, 256, 256, 256, 256,
  256
};

static int sin_fp(int angle) {
    angle %= 360;
    if (angle < 0) angle += 360;
    if (angle <= 90)  return sintab[angle];
    if (angle <= 180) return sintab[180 - angle];
    if (angle <= 270) return -sintab[angle - 180];
    return -sintab[360 - angle];
}

static int cos_fp(int angle) { return sin_fp(angle + 90); }

// ============ GEOMETRY ============
#define PHI 414  // golden ratio * 256

static const int VERTS[12][3] = {
    {-256,  PHI,    0}, { 256,  PHI,    0},
    {-256, -PHI,    0}, { 256, -PHI,    0},
    {   0, -256,  PHI}, {   0,  256,  PHI},
    {   0, -256, -PHI}, {   0,  256, -PHI},
    { PHI,    0, -256}, { PHI,    0,  256},
    {-PHI,    0, -256}, {-PHI,    0,  256},
};

static const int FACES[20][3] = {
    {0,11,5}, {0,5,1}, {0,1,7}, {0,7,10}, {0,10,11},
    {1,5,9},  {5,11,4}, {11,10,2}, {10,7,6}, {7,1,8},
    {3,9,4},  {3,4,2}, {3,2,6}, {3,6,8}, {3,8,9},
    {4,9,5},  {2,4,11}, {6,2,10}, {8,6,7}, {9,8,1},
};

// ============ WORK ============
static int vx[12], vy[12], vz[12];
static int sx[12], sy[12];
static int face_z[20], face_bright[20], face_order[20];
static int face_tri[20][6];

#define CX 160
#define CY 90
#define FOCAL 300
#define Z_OFFSET 2048

static int ang_x = 0, ang_y = 0;

static void rotate_vertex(int i) {
    int x = VERTS[i][0], y = VERTS[i][1], z = VERTS[i][2];
    int c, s, nx, ny, nz;

    c = cos_fp(ang_y); s = sin_fp(ang_y);
    nx = (x * c - z * s) >> 8;
    nz = (x * s + z * c) >> 8;
    x = nx; z = nz;

    c = cos_fp(ang_x); s = sin_fp(ang_x);
    ny = (y * c - z * s) >> 8;
    nz = (y * s + z * c) >> 8;
    y = ny; z = nz;

    vx[i] = x; vy[i] = y; vz[i] = z;
}

static void project_vertex(int i) {
    int denom = vz[i] + Z_OFFSET;
    if (denom < 1) denom = 1;
    sx[i] = (FOCAL * vx[i]) / denom + CX;
    sy[i] = CY - (FOCAL * vy[i]) / denom;   // Y flip: +Y 3D = up on screen
}

static void compute_face(int fi) {
    int a = FACES[fi][0], b = FACES[fi][1], c = FACES[fi][2];

    int e1x = vx[b]-vx[a], e1y = vy[b]-vy[a], e1z = vz[b]-vz[a];
    int e2x = vx[c]-vx[a], e2y = vy[c]-vy[a], e2z = vz[c]-vz[a];

    int nx = e1y*e2z - e1z*e2y;
    int ny = e1z*e2x - e1x*e2z;
    int nz = e1x*e2y - e1y*e2x;

    // L = (0, +181, -181) : light from above and toward camera (-Z)
    int dot = ny * 181 + nz * (-181);
    int bright = dot / 227000;   // |n| ≈ 227000 for unit icosahedron edges
    if (bright < 0) bright = 0;
    if (bright > 256) bright = 256;

    face_bright[fi] = bright;
    face_z[fi] = vz[a] + vz[b] + vz[c];

    face_tri[fi][0] = sx[a]; face_tri[fi][1] = sy[a];
    face_tri[fi][2] = sx[b]; face_tri[fi][3] = sy[b];
    face_tri[fi][4] = sx[c]; face_tri[fi][5] = sy[c];
}

static void render_frame(void) {
    gpx_color(8, 12, 24);
    gpx_cls();

    for (int i = 0; i < 12; i++) {
        rotate_vertex(i);
        project_vertex(i);
    }

    for (int i = 0; i < 20; i++) {
        compute_face(i);
        face_order[i] = i;
    }

    // Sort DESCENDING by z = farthest first (painter's algorithm)
    for (int i = 0; i < 20; i++)
        for (int j = 0; j < 19 - i; j++)
            if (face_z[face_order[j]] < face_z[face_order[j+1]]) {
                int t = face_order[j];
                face_order[j] = face_order[j+1];
                face_order[j+1] = t;
            }

    for (int i = 0; i < 20; i++) {
        int fi = face_order[i];
        int b = face_bright[fi];
        int ba = 40 + ((b * 216) >> 8);   // ambient 40 + diffuse

        int r  = (200 * ba) >> 8;
        int g  = (220 * ba) >> 8;
        int bl = (240 * ba) >> 8;

        gpx_color(r, g, bl);
        gpx_tri(face_tri[fi]);
    }

    ang_y += 3; if (ang_y >= 360) ang_y -= 360;
    ang_x += 1; if (ang_x >= 360) ang_x -= 360;

    gpx_frame();
}

int main(void) {
    while (1) render_frame();
    return 0;
}
