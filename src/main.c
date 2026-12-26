#include <SDL.h>
#include <SDL_ttf.h>
#include <SDL_mixer.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdint.h>

typedef struct { float x, y, z; } Vec3;

/* ================================================================
   EASY SCENE CUSTOMIZATION
   These are the main settings to edit. World distances are in units.
   Put Tung.obj, ambience.mp3, and jumpscare.mp3 in the assets folder.
   SDL2 handles the window/input; SDL2_mixer handles MP3 playback and bit-crushing.
   ================================================================ */
#define SCREEN_COLUMNS 360
#define SCREEN_ROWS    114

#define MAZE_CELLS    8                    /* logical maze cells per side */
#define GRID_SIZE     (MAZE_CELLS * 2 + 1)  /* includes the maze walls */

static struct {
    float cell_size;
    float wall_height;
    float player_speed;
    float player_radius;
    float player_eye_height;
    float mouse_sensitivity;   /* radians per mouse pixel */
    float camera_fov_scale;    /* larger = more zoomed in */
    float enemy_speed;
    float enemy_scale;
    float enemy_collision_radius;
    float enemy_path_refresh;
    float enemy_jumpscare_distance;
    float goal_touch_radius;
    float floor_y;
    int ambience_volume;       /* volume: 0..100 */
    int jumpscare_volume;      /* volume: 0..100 */
    const char *ambience_mp3;
    const char *jumpscare_mp3;
    Vec3 light_direction;
    const char *shade_ramp;    /* darkest to brightest */
    char floor_character_a;
    char floor_character_b;
} GAME = {
    .cell_size = 1.4f,
    .wall_height = 2.7f,
    .player_speed = 4.2f,
    .player_radius = 0.25f,
    .player_eye_height = 0.72f,
    .mouse_sensitivity = 0.0028f,
    .camera_fov_scale = 1.75f,
    .enemy_speed = 2.4f,
    .enemy_scale = 0.62f,
    .enemy_collision_radius = 0.62f,
    .enemy_path_refresh = 0.18f,
    .enemy_jumpscare_distance = 3.8f,
    .goal_touch_radius = 0.85f,
    .floor_y = -0.025f,
    .ambience_volume = 38,
    .jumpscare_volume = 88,
    .ambience_mp3 = "ambience.mp3",
    .jumpscare_mp3 = "jumpscare.mp3",
    .light_direction = {-0.45f, 0.85f, 0.35f},
    .shade_ramp = ".:-=+*#%@",
    .floor_character_a = '.',
    .floor_character_b = ','
};

#define PI 3.14159265358979323846f
#define NEAR_PLANE 0.12f
#define FAR_PLANE  90.0f
#define PLAYER_START_X 1
#define PLAYER_START_Z 1

/* ================================================================
   BASIC TYPES AND RENDER BUFFERS
   ================================================================ */
typedef struct { float x, y, depth; Vec3 world; int visible; } Point;
typedef struct { int a, b, c; } Triangle;

typedef struct {
    Vec3 *vertices;
    Triangle *triangles;
    int vertex_count;
    int triangle_count;
    int vertex_capacity;
    int triangle_capacity;
} Model;

typedef struct {
    Vec3 position;
    float yaw;
    float pitch;
} Camera;

static char canvas[SCREEN_ROWS][SCREEN_COLUMNS];
static float zbuffer[SCREEN_ROWS][SCREEN_COLUMNS];
static unsigned char maze[GRID_SIZE][GRID_SIZE]; /* 1 = wall, 0 = open */

/* Built-in cube used for maze walls and as the missing-model fallback. */
static const Vec3 CUBE_VERTICES[8] = {
    {-1,-1,-1}, { 1,-1,-1}, { 1, 1,-1}, {-1, 1,-1},
    {-1,-1, 1}, { 1,-1, 1}, { 1, 1, 1}, {-1, 1, 1}
};
static const Triangle CUBE_TRIANGLES[12] = {
    {0,1,2}, {0,2,3}, {4,5,6}, {4,6,7},
    {0,1,5}, {0,5,4}, {3,2,6}, {3,6,7},
    {0,3,7}, {0,7,4}, {1,2,6}, {1,6,5}
};
static Model cube_model = {
    (Vec3 *)CUBE_VERTICES, (Triangle *)CUBE_TRIANGLES, 8, 12, 8, 12
};

/* A small extruded five-point star used as the maze exit. */
static const Vec3 STAR_VERTICES[22] = {
    {0, 0, 0.14f},
    {0.00f, 1.00f, 0.14f}, {0.235f, 0.324f, 0.14f},
    {0.951f, 0.309f, 0.14f}, {0.380f, -0.124f, 0.14f},
    {0.588f, -0.809f, 0.14f}, {0.00f, -0.400f, 0.14f},
    {-0.588f, -0.809f, 0.14f}, {-0.380f, -0.124f, 0.14f},
    {-0.951f, 0.309f, 0.14f}, {-0.235f, 0.324f, 0.14f},
    {0, 0, -0.14f},
    {0.00f, 1.00f, -0.14f}, {0.235f, 0.324f, -0.14f},
    {0.951f, 0.309f, -0.14f}, {0.380f, -0.124f, -0.14f},
    {0.588f, -0.809f, -0.14f}, {0.00f, -0.400f, -0.14f},
    {-0.588f, -0.809f, -0.14f}, {-0.380f, -0.124f, -0.14f},
    {-0.951f, 0.309f, -0.14f}, {-0.235f, 0.324f, -0.14f}
};
static const Triangle STAR_TRIANGLES[40] = {
    {0,1,2}, {0,2,3}, {0,3,4}, {0,4,5}, {0,5,6},
    {0,6,7}, {0,7,8}, {0,8,9}, {0,9,10}, {0,10,1},
    {11,13,12}, {11,14,13}, {11,15,14}, {11,16,15}, {11,17,16},
    {11,18,17}, {11,19,18}, {11,20,19}, {11,21,20}, {11,12,21},
    {1,12,13}, {1,13,2}, {2,13,14}, {2,14,3},
    {3,14,15}, {3,15,4}, {4,15,16}, {4,16,5},
    {5,16,17}, {5,17,6}, {6,17,18}, {6,18,7},
    {7,18,19}, {7,19,8}, {8,19,20}, {8,20,9},
    {9,20,21}, {9,21,10}, {10,21,12}, {10,12,1}
};
static Model star_model = {
    (Vec3 *)STAR_VERTICES, (Triangle *)STAR_TRIANGLES, 22, 40, 22, 40
};

/* ================================================================
   SMALL VECTOR / PROJECTION HELPERS
   ================================================================ */
static Vec3 vec3(float x, float y, float z) {
    Vec3 v = {x, y, z};
    return v;
}

static Vec3 sub3(Vec3 a, Vec3 b) {
    return vec3(a.x - b.x, a.y - b.y, a.z - b.z);
}

static Vec3 mul3(Vec3 a, float s) {
    return vec3(a.x * s, a.y * s, a.z * s);
}

static float dot3(Vec3 a, Vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static Vec3 cross3(Vec3 a, Vec3 b) {
    return vec3(a.y*b.z - a.z*b.y,
                a.z*b.x - a.x*b.z,
                a.x*b.y - a.y*b.x);
}

static Vec3 normalize3(Vec3 v) {
    float length = sqrtf(dot3(v, v));
    if (length < 1e-8f) return v;
    return mul3(v, 1.0f / length);
}

static float clampf(float value, float low, float high) {
    return fmaxf(low, fminf(high, value));
}

static Vec3 world_to_camera(Vec3 world, const Camera *camera) {
    Vec3 relative = sub3(world, camera->position);
    float sy = sinf(camera->yaw), cy = cosf(camera->yaw);
    float sp = sinf(camera->pitch), cp = cosf(camera->pitch);

    /* Camera-space coordinates. Yaw zero looks toward world +Z. */
    return vec3(relative.x * cy - relative.z * sy,
                -relative.x * sy * sp + relative.y * cp - relative.z * cy * sp,
                relative.x * sy * cp + relative.y * sp + relative.z * cy * cp);
}

static int project_camera_point(Vec3 camera_point, Vec3 world, float aspect, Point *out) {
    if (camera_point.z < NEAR_PLANE || camera_point.z > FAR_PLANE) {
        out->visible = 0;
        return 0;
    }
    float focal = GAME.camera_fov_scale;
    out->x = (camera_point.x * focal / aspect / camera_point.z + 1.0f)
           * 0.5f * SCREEN_COLUMNS;
    out->y = (1.0f - camera_point.y * focal / camera_point.z)
           * 0.5f * SCREEN_ROWS;
    out->depth = 1.0f / camera_point.z;
    out->world = world;
    out->visible = 1;
    return 1;
}

static char shade_triangle(Point a, Point b, Point c, const Camera *camera) {
    Vec3 normal = normalize3(cross3(sub3(b.world, a.world), sub3(c.world, a.world)));
    if (dot3(normal, sub3(camera->position, a.world)) < 0.0f)
        normal = mul3(normal, -1.0f);

    Vec3 light = normalize3(GAME.light_direction);
    float brightness = clampf(dot3(normal, light), 0.0f, 1.0f);
    size_t count = strlen(GAME.shade_ramp);
    if (count == 0) return '#';
    size_t index = (size_t)lroundf(brightness * (float)(count - 1));
    if (index >= count) index = count - 1;
    return GAME.shade_ramp[index];
}

static float edge_function(Point a, Point b, float x, float y) {
    return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x);
}



static void draw_triangle(Point a, Point b, Point c, const Camera *camera,
                          char forced_character) {
    if (!a.visible || !b.visible || !c.visible) return;

    float area = edge_function(a, b, c.x, c.y);
    if (fabsf(area) < 1e-6f) return;

    int min_x = (int)fmaxf(0.0f, ceilf(fminf(a.x, fminf(b.x, c.x)) - 0.5f));
    int max_x = (int)fminf((float)SCREEN_COLUMNS - 1,
                           floorf(fmaxf(a.x, fmaxf(b.x, c.x)) - 0.5f));
    int min_y = (int)fmaxf(0.0f, ceilf(fminf(a.y, fminf(b.y, c.y)) - 0.5f));
    int max_y = (int)fminf((float)SCREEN_ROWS - 1,
                           floorf(fmaxf(a.y, fmaxf(b.y, c.y)) - 0.5f));

    char character = forced_character ? forced_character : shade_triangle(a, b, c, camera);

    for (int y = min_y; y <= max_y; y++) {
        for (int x = min_x; x <= max_x; x++) {
            float px = (float)x + 0.5f;
            float py = (float)y + 0.5f;
            float wa = edge_function(b, c, px, py) / area;
            float wb = edge_function(c, a, px, py) / area;
            float wc = edge_function(a, b, px, py) / area;
            /* A tiny tolerance prevents shared mesh edges from opening/closing as the
               model is scaled or moves by sub-pixel amounts. */
            const float edge_epsilon = 1e-5f;
            if (wa < -edge_epsilon || wb < -edge_epsilon || wc < -edge_epsilon) continue;
            wa = fmaxf(0.0f, wa);
            wb = fmaxf(0.0f, wb);
            wc = fmaxf(0.0f, wc);
            float weight_sum = wa + wb + wc;
            if (weight_sum <= 1e-8f) continue;
            wa /= weight_sum;
            wb /= weight_sum;
            wc /= weight_sum;

            float depth = wa * a.depth + wb * b.depth + wc * c.depth;
            if (depth > zbuffer[y][x] + 1e-7f) {
                zbuffer[y][x] = depth;
                canvas[y][x] = character;
            }
        }
    }
}

/* ================================================================
   MODEL LOADING
   Reads OBJ vertex positions and polygon faces, triangulated as a fan.
   ================================================================ */
static void *resize_array(void *old_memory, size_t bytes) {
    void *memory = realloc(old_memory, bytes);
    if (!memory) {
        perror("realloc");
        exit(EXIT_FAILURE);
    }
    return memory;
}

static void model_add_triangle(Model *model, int a, int b, int c) {
    if (a < 0 || b < 0 || c < 0 ||
        a >= model->vertex_count || b >= model->vertex_count || c >= model->vertex_count)
        return;

    if (model->triangle_count == model->triangle_capacity) {
        model->triangle_capacity = model->triangle_capacity
            ? model->triangle_capacity * 2 : 1024;
        model->triangles = resize_array(model->triangles,
            (size_t)model->triangle_capacity * sizeof(*model->triangles));
    }

    model->triangles[model->triangle_count++] = (Triangle){a, b, c};
}

/* Portable replacement for POSIX getline; OBJ files can contain long face lines. */
static char *read_file_line(FILE *file) {
    size_t length = 0;
    size_t capacity = 1024;
    char *line = (char *)malloc(capacity);
    if (!line) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }

    int ch;
    while ((ch = fgetc(file)) != EOF) {
        if (length + 1 >= capacity) {
            capacity *= 2;
            line = (char *)resize_array(line, capacity);
        }
        line[length++] = (char)ch;
        if (ch == '\n') break;
    }
    if (length == 0 && ch == EOF) {
        free(line);
        return NULL;
    }
    line[length] = '\0';
    return line;
}

static int load_obj(const char *path, Model *model) {
    FILE *file = fopen(path, "r");
    if (!file) return 0;

    char *line;
    while ((line = read_file_line(file)) != NULL) {
        Vec3 vertex;
        if (sscanf(line, "v %f %f %f", &vertex.x, &vertex.y, &vertex.z) == 3) {
            if (model->vertex_count == model->vertex_capacity) {
                model->vertex_capacity = model->vertex_capacity
                    ? model->vertex_capacity * 2 : 1024;
                model->vertices = resize_array(model->vertices,
                    (size_t)model->vertex_capacity * sizeof(*model->vertices));
            }
            model->vertices[model->vertex_count++] = vertex;
        } else if (line[0] == 'f' && (line[1] == ' ' || line[1] == '\t')) {
            int first = -1, previous = -1;
            for (char *token = strtok(line + 2, " \t\r\n");
                 token; token = strtok(NULL, " \t\r\n")) {
                int obj_index = atoi(token);
                int index = obj_index > 0 ? obj_index - 1 : model->vertex_count + obj_index;
                if (first < 0) first = index;
                else {
                    if (previous >= 0) model_add_triangle(model, first, previous, index);
                    previous = index;
                }
            }
        }
        free(line);
    }

    fclose(file);
    return model->vertex_count > 0 && model->triangle_count > 0;
}

static void fit_model(Model *model) {
    if (model->vertex_count == 0) return;

    Vec3 low = model->vertices[0], high = model->vertices[0];
    for (int i = 1; i < model->vertex_count; i++) {
        Vec3 v = model->vertices[i];
        low.x = fminf(low.x, v.x); high.x = fmaxf(high.x, v.x);
        low.y = fminf(low.y, v.y); high.y = fmaxf(high.y, v.y);
        low.z = fminf(low.z, v.z); high.z = fmaxf(high.z, v.z);
    }

    Vec3 center = vec3((low.x + high.x) * 0.5f,
                       (low.y + high.y) * 0.5f,
                       (low.z + high.z) * 0.5f);
    float radius = 0.0f;
    for (int i = 0; i < model->vertex_count; i++) {
        model->vertices[i] = sub3(model->vertices[i], center);
        radius = fmaxf(radius, sqrtf(dot3(model->vertices[i], model->vertices[i])));
    }

    if (radius > 1e-6f) {
        float factor = 1.0f / radius;
        for (int i = 0; i < model->vertex_count; i++)
            model->vertices[i] = mul3(model->vertices[i], factor);
    }
}

static void free_model(Model *model) {
    free(model->vertices);
    free(model->triangles);
    memset(model, 0, sizeof(*model));
}

/*
 * Clip a triangle in camera space before projection. The old renderer dropped an
 * entire triangle whenever even one vertex crossed the near plane. That made an
 * enlarged OBJ appear to flash as triangles popped in and out. Clipping keeps the
 * visible part of each triangle instead.
 */
typedef struct {
    Vec3 world;
    Vec3 camera;
} ClipVertex;

static ClipVertex clip_intersection(ClipVertex a, ClipVertex b, float plane_z) {
    float denominator = b.camera.z - a.camera.z;
    float t = fabsf(denominator) < 1e-8f ? 0.0f
              : (plane_z - a.camera.z) / denominator;
    t = clampf(t, 0.0f, 1.0f);
    ClipVertex result;
    result.world = vec3(a.world.x + (b.world.x - a.world.x) * t,
                        a.world.y + (b.world.y - a.world.y) * t,
                        a.world.z + (b.world.z - a.world.z) * t);
    result.camera = vec3(a.camera.x + (b.camera.x - a.camera.x) * t,
                         a.camera.y + (b.camera.y - a.camera.y) * t,
                         plane_z);
    return result;
}

static int clip_against_z_plane(const ClipVertex *input, int input_count,
                                ClipVertex *output, float plane_z, int keep_greater) {
    if (input_count == 0) return 0;
    int output_count = 0;
    ClipVertex previous = input[input_count - 1];
    int previous_inside = keep_greater
        ? previous.camera.z >= plane_z : previous.camera.z <= plane_z;

    for (int i = 0; i < input_count; i++) {
        ClipVertex current = input[i];
        int current_inside = keep_greater
            ? current.camera.z >= plane_z : current.camera.z <= plane_z;

        if (current_inside != previous_inside)
            output[output_count++] = clip_intersection(previous, current, plane_z);
        if (current_inside)
            output[output_count++] = current;

        previous = current;
        previous_inside = current_inside;
    }
    return output_count;
}

static void draw_world_triangle(Vec3 wa, Vec3 wb, Vec3 wc,
                                const Camera *camera, float aspect,
                                char forced_character) {
    ClipVertex first[8], second[8];
    first[0] = (ClipVertex){wa, world_to_camera(wa, camera)};
    first[1] = (ClipVertex){wb, world_to_camera(wb, camera)};
    first[2] = (ClipVertex){wc, world_to_camera(wc, camera)};

    int count = clip_against_z_plane(first, 3, second, NEAR_PLANE, 1);
    count = clip_against_z_plane(second, count, first, FAR_PLANE, 0);
    if (count < 3) return;

    Point a, b, c;
    for (int i = 1; i < count - 1; i++) {
        if (!project_camera_point(first[0].camera, first[0].world, aspect, &a) ||
            !project_camera_point(first[i].camera, first[i].world, aspect, &b) ||
            !project_camera_point(first[i + 1].camera, first[i + 1].world, aspect, &c))
            continue;
        draw_triangle(a, b, c, camera, forced_character);
    }
}

/* Transform a mesh around its center, rotate only around Y, then draw clipped triangles. */
static void render_model(const Model *model, Vec3 position, Vec3 scale, float yaw,
                         const Camera *camera, float aspect, Vec3 *world_vertices,
                         char forced_character) {
    float c = cosf(yaw), s = sinf(yaw);

    for (int i = 0; i < model->vertex_count; i++) {
        Vec3 v = model->vertices[i];
        float sx = v.x * scale.x;
        float sy = v.y * scale.y;
        float sz = v.z * scale.z;
        world_vertices[i] = vec3(position.x + sx * c + sz * s,
                                 position.y + sy,
                                 position.z - sx * s + sz * c);
    }

    for (int i = 0; i < model->triangle_count; i++) {
        Triangle t = model->triangles[i];
        draw_world_triangle(world_vertices[t.a], world_vertices[t.b],
                            world_vertices[t.c], camera, aspect, forced_character);
    }
}

/* ================================================================
   RANDOMIZED PERFECT MAZE GENERATION
   ================================================================ */
static void generate_maze(void) {
    memset(maze, 1, sizeof(maze));

    unsigned char visited[MAZE_CELLS][MAZE_CELLS] = {{0}};
    int stack_x[MAZE_CELLS * MAZE_CELLS];
    int stack_z[MAZE_CELLS * MAZE_CELLS];
    int top = 0;

    stack_x[top] = 0;
    stack_z[top] = 0;
    visited[0][0] = 1;
    maze[1][1] = 0;

    static const int dx[4] = {1, -1, 0, 0};
    static const int dz[4] = {0, 0, 1, -1};

    while (top >= 0) {
        int x = stack_x[top];
        int z = stack_z[top];
        int choices[4];
        int choice_count = 0;

        for (int d = 0; d < 4; d++) {
            int nx = x + dx[d], nz = z + dz[d];
            if (nx >= 0 && nx < MAZE_CELLS && nz >= 0 && nz < MAZE_CELLS
                && !visited[nz][nx])
                choices[choice_count++] = d;
        }

        if (choice_count == 0) {
            top--;
            continue;
        }

        int d = choices[rand() % choice_count];
        int nx = x + dx[d], nz = z + dz[d];
        int gx = 1 + 2 * x, gz = 1 + 2 * z;
        int ngx = 1 + 2 * nx, ngz = 1 + 2 * nz;

        maze[gz + dz[d]][gx + dx[d]] = 0;  /* carve the wall between cells */
        maze[ngz][ngx] = 0;
        visited[nz][nx] = 1;

        top++;
        stack_x[top] = nx;
        stack_z[top] = nz;
    }
}

static Vec3 grid_to_world(int gx, int gz) {
    float half = (float)(GRID_SIZE - 1) * 0.5f;
    return vec3(((float)gx - half) * GAME.cell_size, 0.0f,
                ((float)gz - half) * GAME.cell_size);
}

static int world_to_grid(float value) {
    float half = (float)(GRID_SIZE - 1) * 0.5f;
    return (int)lroundf(value / GAME.cell_size + half);
}

static int in_grid(int gx, int gz) {
    return gx >= 0 && gx < GRID_SIZE && gz >= 0 && gz < GRID_SIZE;
}

static int cell_is_wall(int gx, int gz) {
    if (!in_grid(gx, gz)) return 1;
    return maze[gz][gx] != 0;
}

/* Find the nearest open maze-grid cell to a world position. */
static int nearest_open_cell(float wx, float wz, int *out_x, int *out_z) {
    int sx = world_to_grid(wx), sz = world_to_grid(wz);
    if (!in_grid(sx, sz)) return 0;
    if (!cell_is_wall(sx, sz)) {
        *out_x = sx; *out_z = sz;
        return 1;
    }

    for (int radius = 1; radius < GRID_SIZE; radius++) {
        for (int z = sz - radius; z <= sz + radius; z++) {
            for (int x = sx - radius; x <= sx + radius; x++) {
                if (!in_grid(x, z) || (abs(x - sx) != radius && abs(z - sz) != radius))
                    continue;
                if (!cell_is_wall(x, z)) {
                    *out_x = x; *out_z = z;
                    return 1;
                }
            }
        }
    }
    return 0;
}

/* BFS distances are used to place the exit at the far end of the maze. */
static void bfs_distances(int source_x, int source_z,
                          int distance[GRID_SIZE][GRID_SIZE]) {
    int queue_x[GRID_SIZE * GRID_SIZE];
    int queue_z[GRID_SIZE * GRID_SIZE];
    for (int z = 0; z < GRID_SIZE; z++)
        for (int x = 0; x < GRID_SIZE; x++)
            distance[z][x] = -1;

    int head = 0, tail = 0;
    queue_x[tail] = source_x;
    queue_z[tail++] = source_z;
    distance[source_z][source_x] = 0;
    static const int dx[4] = {1, -1, 0, 0};
    static const int dz[4] = {0, 0, 1, -1};

    while (head < tail) {
        int x = queue_x[head], z = queue_z[head++];
        for (int d = 0; d < 4; d++) {
            int nx = x + dx[d], nz = z + dz[d];
            if (cell_is_wall(nx, nz) || distance[nz][nx] >= 0) continue;
            distance[nz][nx] = distance[z][x] + 1;
            queue_x[tail] = nx;
            queue_z[tail++] = nz;
        }
    }
}

/* Put the star at the farthest cell and Tung partway along the route to it. */
static void find_goal_and_enemy_spawn(int *goal_x, int *goal_z,
                                      int *spawn_x, int *spawn_z) {
    int from_start[GRID_SIZE][GRID_SIZE];
    int from_goal[GRID_SIZE][GRID_SIZE];
    bfs_distances(PLAYER_START_X, PLAYER_START_Z, from_start);

    int maximum_distance = -1;
    *goal_x = PLAYER_START_X;
    *goal_z = PLAYER_START_Z;
    for (int z = 0; z < GRID_SIZE; z++) {
        for (int x = 0; x < GRID_SIZE; x++) {
            if (from_start[z][x] > maximum_distance) {
                maximum_distance = from_start[z][x];
                *goal_x = x;
                *goal_z = z;
            }
        }
    }

    bfs_distances(*goal_x, *goal_z, from_goal);
    float target_distance = (float)maximum_distance * 0.56f;
    float best_error = 1e9f;
    *spawn_x = PLAYER_START_X;
    *spawn_z = PLAYER_START_Z;

    for (int z = 0; z < GRID_SIZE; z++) {
        for (int x = 0; x < GRID_SIZE; x++) {
            if (from_start[z][x] < 0 || from_goal[z][x] < 0) continue;
            if (x == PLAYER_START_X && z == PLAYER_START_Z) continue;
            if (x == *goal_x && z == *goal_z) continue;
            if (from_goal[z][x] < 7) continue; /* keep Tung away from the exit */
            float error = fabsf((float)from_start[z][x] - target_distance);
            if (error < best_error) {
                best_error = error;
                *spawn_x = x;
                *spawn_z = z;
            }
        }
    }
}

/* ================================================================
   COLLISION AND ENEMY PATHFINDING
   ================================================================ */
static int position_hits_wall(float x, float z) {
    float r = GAME.player_radius;
    return cell_is_wall(world_to_grid(x - r), world_to_grid(z - r)) ||
           cell_is_wall(world_to_grid(x + r), world_to_grid(z - r)) ||
           cell_is_wall(world_to_grid(x - r), world_to_grid(z + r)) ||
           cell_is_wall(world_to_grid(x + r), world_to_grid(z + r));
}

static void move_player(Camera *camera, float delta_time, const Uint8 *keys,
                        const SDL_Scancode key_w, const SDL_Scancode key_a,
                        const SDL_Scancode key_s, const SDL_Scancode key_d) {
    float forward_input = (keys[key_w] ? 1.0f : 0.0f) - (keys[key_s] ? 1.0f : 0.0f);
    float right_input = (keys[key_d] ? 1.0f : 0.0f) - (keys[key_a] ? 1.0f : 0.0f);
    if (forward_input == 0.0f && right_input == 0.0f) return;

    float length = sqrtf(forward_input * forward_input + right_input * right_input);
    forward_input /= length;
    right_input /= length;

    float sin_yaw = sinf(camera->yaw), cos_yaw = cosf(camera->yaw);
    float move_x = (sin_yaw * forward_input + cos_yaw * right_input)
                 * GAME.player_speed * delta_time;
    float move_z = (cos_yaw * forward_input - sin_yaw * right_input)
                 * GAME.player_speed * delta_time;

    /* Separate axis checks allow sliding along the maze walls. */
    float candidate_x = camera->position.x + move_x;
    if (!position_hits_wall(candidate_x, camera->position.z))
        camera->position.x = candidate_x;

    float candidate_z = camera->position.z + move_z;
    if (!position_hits_wall(camera->position.x, candidate_z))
        camera->position.z = candidate_z;
}

#define MAX_PATH_LENGTH (GRID_SIZE * GRID_SIZE)
typedef struct {
    float x, z;
    float yaw;
    float repath_timer;
    int path_x[MAX_PATH_LENGTH];
    int path_z[MAX_PATH_LENGTH];
    int path_length;
    int path_index;
} Enemy;

static int build_enemy_path(Enemy *enemy, const Camera *camera) {
    int start_x, start_z, target_x, target_z;
    if (!nearest_open_cell(enemy->x, enemy->z, &start_x, &start_z) ||
        !nearest_open_cell(camera->position.x, camera->position.z, &target_x, &target_z))
        return 0;

    int parent[GRID_SIZE][GRID_SIZE];
    int queue_x[MAX_PATH_LENGTH], queue_z[MAX_PATH_LENGTH];
    for (int z = 0; z < GRID_SIZE; z++)
        for (int x = 0; x < GRID_SIZE; x++)
            parent[z][x] = -1;

    int head = 0, tail = 0;
    queue_x[tail] = start_x;
    queue_z[tail++] = start_z;
    parent[start_z][start_x] = start_z * GRID_SIZE + start_x;

    static const int dx[4] = {1, -1, 0, 0};
    static const int dz[4] = {0, 0, 1, -1};

    while (head < tail) {
        int x = queue_x[head], z = queue_z[head++];
        if (x == target_x && z == target_z) break;
        for (int d = 0; d < 4; d++) {
            int nx = x + dx[d], nz = z + dz[d];
            if (cell_is_wall(nx, nz) || parent[nz][nx] != -1) continue;
            parent[nz][nx] = z * GRID_SIZE + x;
            queue_x[tail] = nx;
            queue_z[tail++] = nz;
        }
    }

    if (parent[target_z][target_x] == -1) return 0;

    int reverse_x[MAX_PATH_LENGTH], reverse_z[MAX_PATH_LENGTH];
    int count = 0;
    int x = target_x, z = target_z;
    while (count < MAX_PATH_LENGTH) {
        reverse_x[count] = x;
        reverse_z[count] = z;
        count++;
        if (x == start_x && z == start_z) break;
        int parent_index = parent[z][x];
        x = parent_index % GRID_SIZE;
        z = parent_index / GRID_SIZE;
    }

    enemy->path_length = count;
    enemy->path_index = 0;
    for (int i = 0; i < count; i++) {
        enemy->path_x[i] = reverse_x[count - 1 - i];
        enemy->path_z[i] = reverse_z[count - 1 - i];
    }
    if (enemy->path_length > 1) enemy->path_index = 1;
    return 1;
}

static void update_enemy(Enemy *enemy, const Camera *camera, float delta_time) {
    enemy->repath_timer -= delta_time;
    if (enemy->repath_timer <= 0.0f || enemy->path_length == 0 ||
        enemy->path_index >= enemy->path_length) {
        (void)build_enemy_path(enemy, camera);
        enemy->repath_timer = GAME.enemy_path_refresh;
    }

    if (enemy->path_length <= 1 || enemy->path_index >= enemy->path_length) return;

    Vec3 target = grid_to_world(enemy->path_x[enemy->path_index],
                                enemy->path_z[enemy->path_index]);
    float dx = target.x - enemy->x;
    float dz = target.z - enemy->z;
    float distance = sqrtf(dx * dx + dz * dz);

    if (distance < 0.07f) {
        enemy->x = target.x;
        enemy->z = target.z;
        enemy->path_index++;
        return;
    }

    enemy->yaw = atan2f(dx, dz);
    float step = fminf(GAME.enemy_speed * delta_time, distance);
    enemy->x += (dx / distance) * step;
    enemy->z += (dz / distance) * step;
}

/* ================================================================
   3D WORLD DRAWING: FLOOR, MAZE WALLS, AND TUNG
   ================================================================ */
static void draw_floor_tile(int gx, int gz, const Camera *camera, float aspect) {
    Vec3 center = grid_to_world(gx, gz);
    float half = GAME.cell_size * 0.5f;
    float y = GAME.floor_y;
    Vec3 p0 = vec3(center.x-half, y, center.z-half);
    Vec3 p1 = vec3(center.x+half, y, center.z-half);
    Vec3 p2 = vec3(center.x+half, y, center.z+half);
    Vec3 p3 = vec3(center.x-half, y, center.z+half);
    char tile = ((gx + gz) & 1) ? GAME.floor_character_a : GAME.floor_character_b;
    draw_world_triangle(p0, p1, p2, camera, aspect, tile);
    draw_world_triangle(p0, p2, p3, camera, aspect, tile);
}

static void render_world(const Camera *camera, const Model *tung,
                         Vec3 *tung_world_vertices, const Enemy *enemy,
                         int goal_x, int goal_z, float star_rotation,
                         Vec3 *star_world_vertices, float aspect) {
    memset(canvas, ' ', sizeof(canvas));
    memset(zbuffer, 0, sizeof(zbuffer));

    /* The floor is a real horizontal plane, tiled for visible depth cues. */
    for (int gz = 0; gz < GRID_SIZE; gz++)
        for (int gx = 0; gx < GRID_SIZE; gx++)
            draw_floor_tile(gx, gz, camera, aspect);

    /* Every solid maze cell is rendered as a 3D wall block. */
    Vec3 wall_scale = vec3(GAME.cell_size * 0.5f,
                           GAME.wall_height * 0.5f,
                           GAME.cell_size * 0.5f);
    Vec3 cube_world[8];
    for (int gz = 0; gz < GRID_SIZE; gz++) {
        for (int gx = 0; gx < GRID_SIZE; gx++) {
            if (!maze[gz][gx]) continue;
            Vec3 base = grid_to_world(gx, gz);
            Vec3 wall_position = vec3(base.x, GAME.wall_height * 0.5f, base.z);
            render_model(&cube_model, wall_position, wall_scale, 0.0f,
                         camera, aspect, cube_world, '#');
        }
    }

    /* The exit star floats and rotates at the far end of the maze. */
    Vec3 goal = grid_to_world(goal_x, goal_z);
    float bob = 0.10f * sinf(star_rotation * 2.0f);
    render_model(&star_model, vec3(goal.x, 1.35f + bob, goal.z),
                 vec3(0.72f, 0.72f, 0.16f), star_rotation,
                 camera, aspect, star_world_vertices, '*');

    /* Tung's OBJ mesh is placed at floor level and faces the player. */
    Vec3 tung_position = vec3(enemy->x, GAME.enemy_scale, enemy->z);
    Vec3 tung_scale = vec3(GAME.enemy_scale, GAME.enemy_scale, GAME.enemy_scale);
    render_model(tung, tung_position, tung_scale, enemy->yaw,
                 camera, aspect, tung_world_vertices, 0);

    canvas[SCREEN_ROWS / 2][SCREEN_COLUMNS / 2] = '+';
}

/* ================================================================
   CROSS-PLATFORM SDL2 WINDOW, FONT, AND MOUSE CAPTURE
   ================================================================ */
typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    TTF_Font *font;
    int char_width;
    int line_height;
    int window_width;
    int window_height;
    int pointer_grabbed;
} WindowState;

static int file_exists(const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file) return 0;
    fclose(file);
    return 1;
}

/* Resolve resources beside the executable. In a macOS .app, resources live in
   Contents/Resources/assets; development builds use ./assets instead. */
static int resolve_asset_path(const char *filename, char *out, size_t out_size) {
    char *base = SDL_GetBasePath();
    if (!base) {
        if (snprintf(out, out_size, "assets/%s", filename) > 0 && file_exists(out)) return 1;
        if (snprintf(out, out_size, "%s", filename) > 0 && file_exists(out)) return 1;
        return 0;
    }
#if defined(__APPLE__)
    if (snprintf(out, out_size, "%s../Resources/assets/%s", base, filename) > 0 &&
        file_exists(out)) {
        SDL_free(base);
        return 1;
    }
#endif
    if (snprintf(out, out_size, "%sassets/%s", base, filename) > 0 && file_exists(out)) {
        SDL_free(base);
        return 1;
    }
    SDL_free(base);
    if (snprintf(out, out_size, "assets/%s", filename) > 0 && file_exists(out)) return 1;
    if (snprintf(out, out_size, "%s", filename) > 0 && file_exists(out)) return 1;
    return 0;
}

static int create_window(WindowState *state, const char *font_path) {
    memset(state, 0, sizeof(*state));

    state->font = TTF_OpenFont(font_path, 12);
    if (!state->font) {
        fprintf(stderr, "Could not load bundled font '%s': %s\n", font_path, TTF_GetError());
        return 0;
    }
    if (TTF_SizeUTF8(state->font, "M", &state->char_width, &state->line_height) != 0 ||
        state->char_width <= 0 || state->line_height <= 0) {
        fprintf(stderr, "Could not measure bundled font: %s\n", TTF_GetError());
        TTF_CloseFont(state->font);
        state->font = NULL;
        return 0;
    }

    state->window_width = SCREEN_COLUMNS * state->char_width;
    state->window_height = (SCREEN_ROWS + 2) * state->line_height + 8;
    state->window = SDL_CreateWindow("Tung's Maze - WASD + Mouse Look",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1440, 900,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!state->window) {
        fprintf(stderr, "Could not create SDL window: %s\n", SDL_GetError());
        TTF_CloseFont(state->font);
        state->font = NULL;
        return 0;
    }

    state->renderer = SDL_CreateRenderer(state->window, -1,
        SDL_RENDERER_ACCELERATED);
    if (!state->renderer)
        state->renderer = SDL_CreateRenderer(state->window, -1, SDL_RENDERER_SOFTWARE);
    if (!state->renderer) {
        fprintf(stderr, "Could not create SDL renderer: %s\n", SDL_GetError());
        SDL_DestroyWindow(state->window);
        TTF_CloseFont(state->font);
        memset(state, 0, sizeof(*state));
        return 0;
    }

    SDL_SetRenderDrawBlendMode(state->renderer, SDL_BLENDMODE_BLEND);
    if (SDL_SetRelativeMouseMode(SDL_TRUE) == 0) {
        state->pointer_grabbed = 1;
    } else {
        fprintf(stderr, "Warning: relative mouse capture unavailable: %s\n", SDL_GetError());
    }
    return 1;
}

static void destroy_window(WindowState *state) {
    if (state->pointer_grabbed) SDL_SetRelativeMouseMode(SDL_FALSE);
    if (state->renderer) SDL_DestroyRenderer(state->renderer);
    if (state->window) SDL_DestroyWindow(state->window);
    if (state->font) TTF_CloseFont(state->font);
    memset(state, 0, sizeof(*state));
}

static int choosing = 1;

static void set_difficulty(int level) {
    const float speed[3]  = {1.2f, 1.8f, 2.4f};
    const float radius[3] = {0.25f, 0.40f, 0.62f};
    const int openings[3] = {6, 3, 0};   /* extra paths to get around Tung */

    GAME.enemy_speed = speed[level];
    GAME.enemy_collision_radius = radius[level];

    for (int made = 0; made < openings[level]; ) {
        int x = 1 + rand() % (GRID_SIZE - 2);
        int z = 1 + rand() % (GRID_SIZE - 2);
        if (((x + z) & 1) && maze[z][x]) { maze[z][x] = 0; made++; }
    }
}

static void blit_text(SDL_Surface *target, TTF_Font *font, const char *text,
                      int x, int y, SDL_Color color) {
    if (!text || !*text) return;
    SDL_Surface *surface = TTF_RenderUTF8_Solid(font, text, color);
    if (!surface) return;
    SDL_Rect destination = {x, y, surface->w, surface->h};
    SDL_BlitSurface(surface, NULL, target, &destination);
    SDL_FreeSurface(surface);
}

static void draw_screen(WindowState *state, const Camera *camera, int model_loaded,
                        int dead, int won) {
    SDL_Surface *frame = SDL_CreateRGBSurfaceWithFormat(0,
        state->window_width, state->window_height, 32, SDL_PIXELFORMAT_RGBA32);
    if (!frame) return;
    SDL_FillRect(frame, NULL, SDL_MapRGB(frame->format, 0, 0, 0));
    SDL_Color white = {245, 245, 245, 255};

    if (choosing) {
        const char *message = "Press 1 = Easy, 2 = Normal, 3 = Hard";
        SDL_Surface *line = TTF_RenderUTF8_Solid(state->font, message, white);
        if (line) {
            SDL_Rect destination = {
                (state->window_width - line->w) / 2,
                state->window_height / 2 - line->h / 2,
                line->w, line->h
            };
            SDL_BlitSurface(line, NULL, frame, &destination);
            SDL_FreeSurface(line);
        }
    } else if (!dead && !won) {
        char row[SCREEN_COLUMNS + 1];
        for (int y = 0; y < SCREEN_ROWS; y++) {
            memcpy(row, canvas[y], SCREEN_COLUMNS);
            row[SCREEN_COLUMNS] = '\0';
            blit_text(frame, state->font, row, 0, y * state->line_height, white);
        }

        char status[256];
        int status_y = SCREEN_ROWS * state->line_height + 2;
        snprintf(status, sizeof(status),
                 "WASD move | Mouse look locked | Find the rotating * | ESC/Q quit");
        blit_text(frame, state->font, status, 4, status_y, white);

        snprintf(status, sizeof(status),
                 "Tung: %s | Position: %.1f, %.1f | Reach the star to escape",
                 model_loaded ? "Tung.obj" : "placeholder cube (Tung.obj missing)",
                 camera->position.x, camera->position.z);
        blit_text(frame, state->font, status, 4,
                  status_y + state->line_height, white);
    } else {
        const char *message = dead ? "You died" : "You escaped!";
        SDL_Surface *line = TTF_RenderUTF8_Solid(state->font, message, white);
        if (line) {
            SDL_Rect destination = {
                (state->window_width - line->w) / 2,
                state->window_height / 2 - line->h,
                line->w, line->h
            };
            SDL_BlitSurface(line, NULL, frame, &destination);
            SDL_FreeSurface(line);
        }
        const char *hint = dead ? "SPACE = respawn | Q = quit" : "Press Q or ESC to exit";
        line = TTF_RenderUTF8_Solid(state->font, hint, white);
        if (line) {
            SDL_Rect destination = {
                (state->window_width - line->w) / 2,
                state->window_height / 2 + state->line_height,
                line->w, line->h
            };
            SDL_BlitSurface(line, NULL, frame, &destination);
            SDL_FreeSurface(line);
        }
    }

    SDL_Texture *texture = SDL_CreateTextureFromSurface(state->renderer, frame);
    if (texture) {
        int output_w = 0, output_h = 0;
        SDL_GetRendererOutputSize(state->renderer, &output_w, &output_h);
        float scale_x = (float)output_w / (float)state->window_width;
        float scale_y = (float)output_h / (float)state->window_height;
        float scale = fminf(scale_x, scale_y);
        SDL_Rect destination = {
            (int)((output_w - state->window_width * scale) * 0.5f),
            (int)((output_h - state->window_height * scale) * 0.5f),
            (int)(state->window_width * scale),
            (int)(state->window_height * scale)
        };
        SDL_SetRenderDrawColor(state->renderer, 0, 0, 0, 255);
        SDL_RenderClear(state->renderer);
        SDL_RenderCopy(state->renderer, texture, NULL, &destination);
        SDL_RenderPresent(state->renderer);
        SDL_DestroyTexture(texture);
    }
    SDL_FreeSurface(frame);
}

/* ================================================================
   CROSS-PLATFORM MP3 AUDIO
   SDL_mixer decodes MP3 files. The ambience receives a 5-bit, sample-and-hold
   effect in the mixer callback; the jumpscare remains full quality.
   ================================================================ */
typedef struct {
    Mix_Chunk *ambience;
    Mix_Chunk *jumpscare;
    int audio_open;
    int ambience_channel;
    int jumpscare_channel;
    unsigned int crusher_frames;
    int16_t crusher_left;
    int16_t crusher_right;
    int crusher_initialized;
} AudioState;

static int16_t quantize_5bit(int16_t sample) {
    int value = (int)sample + 32768;
    int quantized = (value + 1024) / 2048;
    if (quantized < 0) quantized = 0;
    if (quantized > 31) quantized = 31;
    return (int16_t)(quantized * 2048 - 32768);
}

static void ambience_bitcrusher(int channel, void *stream, int length, void *userdata) {
    (void)channel;
    AudioState *audio = (AudioState *)userdata;
    int16_t *samples = (int16_t *)stream;
    int frames = length / (int)(sizeof(int16_t) * 2);
    for (int i = 0; i < frames; i++) {
        int16_t left = samples[i * 2];
        int16_t right = samples[i * 2 + 1];
        /* 36 output frames at 44.1 kHz approximates the original 11.025 kHz
           downsample followed by a 9-sample hold. */
        if (!audio->crusher_initialized || audio->crusher_frames % 36u == 0u) {
            audio->crusher_left = quantize_5bit(left);
            audio->crusher_right = quantize_5bit(right);
            audio->crusher_initialized = 1;
        }
        samples[i * 2] = audio->crusher_left;
        samples[i * 2 + 1] = audio->crusher_right;
        audio->crusher_frames++;
    }
}

static void start_ambience(AudioState *audio) {
    memset(audio, 0, sizeof(*audio));
    audio->ambience_channel = 0;
    audio->jumpscare_channel = 1;

    Mix_Init(MIX_INIT_MP3);
    if (Mix_OpenAudio(44100, AUDIO_S16SYS, 2, 2048) != 0) {
        fprintf(stderr, "[audio] SDL_mixer could not open audio: %s\n", Mix_GetError());
        Mix_Quit();
        return;
    }
    audio->audio_open = 1;
    Mix_AllocateChannels(2);

    char path[4096];
    if (resolve_asset_path("ambience.mp3", path, sizeof(path))) {
        audio->ambience = Mix_LoadWAV(path);
        if (!audio->ambience) {
            fprintf(stderr, "[audio] Could not load ambience.mp3: %s\n", Mix_GetError());
        } else {
            audio->crusher_frames = 0;
            audio->crusher_initialized = 0;
            Mix_RegisterEffect(audio->ambience_channel, ambience_bitcrusher, NULL, audio);
            Mix_Volume(audio->ambience_channel,
                       MIX_MAX_VOLUME * GAME.ambience_volume / 100);
            Mix_PlayChannel(audio->ambience_channel, audio->ambience, -1);
        }
    } else {
        fprintf(stderr, "[audio] Put ambience.mp3 in the assets folder to enable ambience.\n");
    }

    if (resolve_asset_path("jumpscare.mp3", path, sizeof(path))) {
        audio->jumpscare = Mix_LoadWAV(path);
        if (!audio->jumpscare)
            fprintf(stderr, "[audio] Could not load jumpscare.mp3: %s\n", Mix_GetError());
    } else {
        fprintf(stderr, "[audio] Put jumpscare.mp3 in the assets folder to enable the jumpscare sound.\n");
    }
}

static void play_jumpscare(AudioState *audio) {
    if (!audio->audio_open || !audio->jumpscare) return;
    if (Mix_Playing(audio->jumpscare_channel)) return;
    Mix_Volume(audio->jumpscare_channel,
               MIX_MAX_VOLUME * GAME.jumpscare_volume / 100);
    Mix_PlayChannel(audio->jumpscare_channel, audio->jumpscare, 0);
}

static void stop_audio(AudioState *audio) {
    if (!audio->audio_open) return;
    Mix_HaltChannel(-1);
    Mix_UnregisterAllEffects(audio->ambience_channel);
    if (audio->ambience) Mix_FreeChunk(audio->ambience);
    if (audio->jumpscare) Mix_FreeChunk(audio->jumpscare);
    Mix_CloseAudio();
    Mix_Quit();
    memset(audio, 0, sizeof(*audio));
}

/* ================================================================
   GAME LOOP AND INPUT
   ================================================================ */
static void reset_camera(Camera *camera) {
    Vec3 start = grid_to_world(PLAYER_START_X, PLAYER_START_Z);
    camera->position = vec3(start.x, GAME.player_eye_height, start.z);
    camera->yaw = 0.0f;
    camera->pitch = 0.0f;

    /* Face the first carved corridor so the player starts looking into the maze. */
    if (!cell_is_wall(2, 1)) camera->yaw = PI * 0.5f;
    else if (!cell_is_wall(1, 2)) camera->yaw = 0.0f;
    else if (!cell_is_wall(0, 1)) camera->yaw = -PI * 0.5f;
    else camera->yaw = PI;
}

int main(int argc, char **argv) {
    srand((unsigned int)time(NULL));
    generate_maze();

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "Could not initialize SDL: %s\n", SDL_GetError());
        return EXIT_FAILURE;
    }
    if (TTF_Init() != 0) {
        fprintf(stderr, "Could not initialize SDL_ttf: %s\n", TTF_GetError());
        SDL_Quit();
        return EXIT_FAILURE;
    }

    char font_path[4096];
    if (!resolve_asset_path("DejaVuSansMono.ttf", font_path, sizeof(font_path))) {
        fprintf(stderr, "Could not find assets/DejaVuSansMono.ttf.\n");
        TTF_Quit();
        SDL_Quit();
        return EXIT_FAILURE;
    }

    char default_obj_path[4096];
    const char *obj_path = (argc > 1) ? argv[1] : NULL;
    if (!obj_path || !*obj_path) {
        if (!resolve_asset_path("Tung.obj", default_obj_path, sizeof(default_obj_path)))
            snprintf(default_obj_path, sizeof(default_obj_path), "assets/Tung.obj");
        obj_path = default_obj_path;
    }

    Model tung = {0};
    int model_loaded = load_obj(obj_path, &tung);
    if (model_loaded) {
        fit_model(&tung);
        fprintf(stderr, "Loaded %s: %d vertices, %d triangles\n",
                obj_path, tung.vertex_count, tung.triangle_count);
    } else {
        fprintf(stderr, "Could not load '%s'. Using a cube until Tung.obj is placed in assets/.\n",
                obj_path);
        tung = cube_model;
    }

    Vec3 *tung_world_vertices = (Vec3 *)calloc((size_t)tung.vertex_count,
                                               sizeof(*tung_world_vertices));
    Vec3 star_world_vertices[22];
    if (!tung_world_vertices) {
        perror("calloc");
        if (model_loaded) free_model(&tung);
        TTF_Quit();
        SDL_Quit();
        return EXIT_FAILURE;
    }

    WindowState window;
    if (!create_window(&window, font_path)) {
        free(tung_world_vertices);
        if (model_loaded) free_model(&tung);
        TTF_Quit();
        SDL_Quit();
        return EXIT_FAILURE;
    }

    Camera camera;
    reset_camera(&camera);

    int goal_x, goal_z, enemy_spawn_x, enemy_spawn_z;
    find_goal_and_enemy_spawn(&goal_x, &goal_z, &enemy_spawn_x, &enemy_spawn_z);
    Vec3 enemy_start = grid_to_world(enemy_spawn_x, enemy_spawn_z);
    Enemy enemy = {
        .x = enemy_start.x,
        .z = enemy_start.z,
        .yaw = 0.0f,
        .repath_timer = 0.0f,
        .path_length = 0,
        .path_index = 0
    };

    AudioState audio;
    start_ambience(&audio);
    int jumpscare_armed = 1;

    int running = 1;
    int dead = 0;
    int won = 0;
    float star_rotation = 0.0f;
    float aspect = ((float)SCREEN_COLUMNS * (float)window.char_width) /
                   ((float)SCREEN_ROWS * (float)window.line_height);
    if (aspect < 0.1f) aspect = 1.0f;

    Uint64 previous = SDL_GetPerformanceCounter();
    const double frequency = (double)SDL_GetPerformanceFrequency();

    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                running = 0;
            } else if (event.type == SDL_KEYDOWN && !event.key.repeat) {
                SDL_Scancode key = event.key.keysym.scancode;
                if (key == SDL_SCANCODE_Q || key == SDL_SCANCODE_ESCAPE) running = 0;
                if (key == SDL_SCANCODE_R && !dead && !won) reset_camera(&camera);
                if (choosing && key >= SDL_SCANCODE_1 && key <= SDL_SCANCODE_3) {
                    set_difficulty((int)(key - SDL_SCANCODE_1));
                    choosing = 0;
                }
                if (dead && key == SDL_SCANCODE_SPACE) {
                    reset_camera(&camera);
                    enemy.x = enemy_start.x;
                    enemy.z = enemy_start.z;
                    enemy.path_length = 0;
                    enemy.path_index = 0;
                    dead = 0;
                    jumpscare_armed = 1;
                    if (SDL_SetRelativeMouseMode(SDL_TRUE) == 0)
                        window.pointer_grabbed = 1;
                }
            } else if (event.type == SDL_MOUSEMOTION && window.pointer_grabbed && !dead && !won) {
                camera.yaw += (float)event.motion.xrel * GAME.mouse_sensitivity;
                camera.pitch -= (float)event.motion.yrel * GAME.mouse_sensitivity;
                camera.pitch = clampf(camera.pitch, -1.48f, 1.48f);
            } else if (event.type == SDL_WINDOWEVENT) {
                if (event.window.event == SDL_WINDOWEVENT_FOCUS_LOST && window.pointer_grabbed) {
                    SDL_SetRelativeMouseMode(SDL_FALSE);
                    window.pointer_grabbed = 0;
                } else if (event.window.event == SDL_WINDOWEVENT_FOCUS_GAINED &&
                           !dead && !won && !window.pointer_grabbed) {
                    if (SDL_SetRelativeMouseMode(SDL_TRUE) == 0)
                        window.pointer_grabbed = 1;
                }
            }
        }

        Uint64 current = SDL_GetPerformanceCounter();
        float delta_time = (float)((double)(current - previous) / frequency);
        previous = current;
        delta_time = clampf(delta_time, 0.0f, 0.05f);

        if (!dead && !won) {
            const Uint8 *keys = SDL_GetKeyboardState(NULL);
            move_player(&camera, delta_time, keys,
                        SDL_SCANCODE_W, SDL_SCANCODE_A,
                        SDL_SCANCODE_S, SDL_SCANCODE_D);
            update_enemy(&enemy, &camera, delta_time);
            star_rotation += delta_time * 1.8f;

            float dx = enemy.x - camera.position.x;
            float dz = enemy.z - camera.position.z;
            float enemy_distance = sqrtf(dx * dx + dz * dz);

            if (jumpscare_armed && enemy_distance <= GAME.enemy_jumpscare_distance) {
                play_jumpscare(&audio);
                jumpscare_armed = 0;
            } else if (!jumpscare_armed &&
                       enemy_distance > GAME.enemy_jumpscare_distance + 2.0f) {
                jumpscare_armed = 1;
            }

            float touch_distance = GAME.enemy_collision_radius + GAME.player_radius;
            if (enemy_distance < touch_distance) {
                dead = 1;
                puts("You died");
                fflush(stdout);
                play_jumpscare(&audio);
                if (window.pointer_grabbed) {
                    SDL_SetRelativeMouseMode(SDL_FALSE);
                    window.pointer_grabbed = 0;
                }
            }

            Vec3 goal = grid_to_world(goal_x, goal_z);
            float goal_dx = goal.x - camera.position.x;
            float goal_dz = goal.z - camera.position.z;
            if (goal_dx * goal_dx + goal_dz * goal_dz <
                GAME.goal_touch_radius * GAME.goal_touch_radius) {
                won = 1;
                puts("You escaped!");
                fflush(stdout);
                if (window.pointer_grabbed) {
                    SDL_SetRelativeMouseMode(SDL_FALSE);
                    window.pointer_grabbed = 0;
                }
            }

            render_world(&camera, &tung, tung_world_vertices, &enemy,
                         goal_x, goal_z, star_rotation, star_world_vertices, aspect);
        }

        draw_screen(&window, &camera, model_loaded, dead, won);
        SDL_Delay(12);
    }

    stop_audio(&audio);
    destroy_window(&window);
    free(tung_world_vertices);
    if (model_loaded) free_model(&tung);
    TTF_Quit();
    SDL_Quit();
    return EXIT_SUCCESS;
}
