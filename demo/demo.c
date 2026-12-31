// A small PS2 program to try EE2Native with: a turning cube with a colour for each side.
// Build it with the PS2DEV toolchain (`make`), or use the finished demo.elf next to this file.
#include <dma.h>
#include <draw.h>
#include <draw3d.h>
#include <graph.h>
#include <gs_psm.h>
#include <kernel.h>
#include <math3d.h>
#include <packet.h>
#include <stdio.h>
#include <tamtypes.h>

#define WIDTH 640
#define HEIGHT 448
#define SIZE 14.0f

static const VECTOR corners[8] __attribute__((aligned(16))) = {
    {-SIZE, -SIZE, SIZE, 1.0f},  {SIZE, -SIZE, SIZE, 1.0f},  {SIZE, SIZE, SIZE, 1.0f},  {-SIZE, SIZE, SIZE, 1.0f},
    {-SIZE, -SIZE, -SIZE, 1.0f}, {SIZE, -SIZE, -SIZE, 1.0f}, {SIZE, SIZE, -SIZE, 1.0f}, {-SIZE, SIZE, -SIZE, 1.0f}};
static const unsigned char sides[6][4] = {{0, 1, 2, 3}, {5, 4, 7, 6}, {4, 0, 3, 7}, {1, 5, 6, 2}, {3, 2, 6, 7}, {4, 5, 1, 0}};
static const unsigned char paint[6][3] = {{230, 70, 60}, {240, 160, 40}, {70, 170, 90}, {50, 120, 220}, {240, 220, 90}, {150, 90, 200}};

static VECTOR projected[8] __attribute__((aligned(16)));
static xyz_t points[8] __attribute__((aligned(16)));

static float turnTo(float angle, float step)
{
    angle += step;
    return angle > 3.14159f ? angle - 6.28318f : angle;
}

int main(void)
{
    framebuffer_t frame = {0, WIDTH, HEIGHT, GS_PSM_32, 0};
    zbuffer_t depth = {DRAW_ENABLE, ZTEST_METHOD_GREATER_EQUAL, 0, GS_ZBUF_32, 0};
    VECTOR position = {0.0f, 0.0f, 0.0f, 1.0f}, rotation = {0.5f, 0.6f, 0.0f, 1.0f};
    VECTOR camera = {0.0f, 0.0f, 100.0f, 1.0f}, look = {0.0f, 0.0f, 0.0f, 1.0f};
    MATRIX world, view, screen, all;
    prim_t prim = {PRIM_TRIANGLE, PRIM_SHADE_FLAT, DRAW_DISABLE, DRAW_DISABLE, DRAW_DISABLE, DRAW_DISABLE, PRIM_MAP_ST, PRIM_UNFIXED};
    color_t base;
    unsigned int count = 0;

    printf("EE2Native demo: hello from the PlayStation 2 side\n");

    dma_channel_initialize(DMA_CHANNEL_GIF, NULL, 0);
    dma_channel_fast_waits(DMA_CHANNEL_GIF);
    frame.address = graph_vram_allocate(WIDTH, HEIGHT, frame.psm, GRAPH_ALIGN_PAGE);
    depth.address = graph_vram_allocate(WIDTH, HEIGHT, depth.zsm, GRAPH_ALIGN_PAGE);
    graph_initialize(frame.address, WIDTH, HEIGHT, frame.psm, 0, 0);

    packet_t *packet = packet_init(200, PACKET_NORMAL);
    qword_t *q = draw_setup_environment(packet->data, 0, &frame, &depth);
    q = draw_primitive_xyoffset(q, 0, 2048 - WIDTH / 2, 2048 - HEIGHT / 2);
    q = draw_finish(q);
    dma_channel_send_normal(DMA_CHANNEL_GIF, packet->data, q - packet->data, 0, 0);
    draw_wait_finish();

    base.r = base.g = base.b = base.a = 0x80;
    base.q = 1.0f;
    create_view_screen(screen, graph_aspect_ratio(), -3.0f, 3.0f, -3.0f, 3.0f, 1.0f, 2000.0f);
    create_world_view(view, camera, look);

    for (;;)
    {
        int side, corner;
        rotation[0] = turnTo(rotation[0], 0.008f);
        rotation[1] = turnTo(rotation[1], 0.013f);
        create_local_world(world, position, rotation);
        create_local_screen(all, world, view, screen);
        calculate_vertices(projected, 8, (VECTOR *)corners, all);
        draw_convert_xyz(points, 2048, 2048, 32, 8, (vertex_f_t *)projected);

        q = draw_disable_tests(packet->data, 0, &depth);
        q = draw_clear(q, 0, 2048 - WIDTH / 2, 2048 - HEIGHT / 2, WIDTH, HEIGHT, 24, 26, 34);
        q = draw_enable_tests(q, 0, &depth);
        q = draw_prim_start(q, 0, &prim, &base);
        for (side = 0; side < 6; ++side)
        {
            static const unsigned char order[6] = {0, 1, 2, 0, 2, 3};
            color_t color;
            color.r = paint[side][0];
            color.g = paint[side][1];
            color.b = paint[side][2];
            color.a = 0x80;
            color.q = 1.0f;
            for (corner = 0; corner < 6; ++corner, ++q)
            {
                q->dw[0] = color.rgbaq;
                q->dw[1] = points[sides[side][order[corner]]].xyz;
            }
        }
        q = draw_prim_end(q, 2, DRAW_RGBAQ_REGLIST);
        q = draw_finish(q);
        dma_channel_send_normal(DMA_CHANNEL_GIF, packet->data, q - packet->data, 0, 0);
        draw_wait_finish();
        graph_wait_vsync();

        if (++count % 300 == 0)
            printf("EE2Native demo: %u frames\n", count);
    }
    return 0;
}
