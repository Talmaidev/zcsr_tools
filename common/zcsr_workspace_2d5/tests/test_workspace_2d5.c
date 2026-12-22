/* In-repo host-side test for the fixed 2.5D light workspace demo.
 *
 * The demo module exports a runtime-shell module descriptor (light2d_module)
 * plus a small public API surface. This test acts as the minimal legal host: it
 * links the real zcsr_workspace_2d5 archive so workspace_2d5.o (not only the
 * key-contract object) participates in the link, links the real engine
 * targets, and supplies the one runtime-shell hook the module calls outside
 * the renderer: the fixed mouse-position getter.
 *
 * The renderer, frame and shutdown paths own an OpenGL surface and an engine
 * renderer that only the integrating product host can provide; this test does
 * not fake them. It drives the host-independent initializer, public API surface
 * 固定 2.5D light workspace 演示的仓内 host 侧测试。演示模块导出 runtime-shell
 * 模块描述符和小型 public API surface；本测试作为最小合法 host，链接真实
 * zcsr_workspace_2d5 archive、真实 engine targets，并提供模块在 renderer 之外
 * 调用的固定鼠标位置获取钩子。renderer、frame 和 shutdown 所需 OpenGL surface
 * 与 engine renderer 只能由集成产品 host 提供，测试不伪造这些依赖。
 * and module wiring and asserts deterministic camera pitch and callback state.
 */
#include "zcsr_workspace_2d5.h"
#include "zcsr_runtime_shell.h"
#include "zcsr/input.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>

/* Exported by workspace_2d5.c: the standalone legacy module initializer and
 * the runtime-shell module descriptor populated by the demo. */
extern void light2d_module_init(void);
extern const zcsr_runtime_shell_module light2d_module;

/* Minimal host implementation of the shell mouse hook. The runtime repo owns
 * the real window/input loop; the test never drives a frame, so a fixed
 * position is a lawful host stub rather than an engine replacement. */
void zcsr_runtime_shell_get_mouse_position(int* x, int* y)
{
    if (x) *x = 240;
    if (y) *y = 160;
}

static bool near_deg(float got, float want)
{
    return fabsf(got - want) < 0.5f;
}

int main(void)
{
    const zcsr_runtime_shell_module* m = &light2d_module;

    assert(m->title != NULL && m->title[0] != '\0');
    assert(m->init != NULL && m->shutdown != NULL);
    assert(m->frame != NULL && m->key != NULL);

    /* Before the runtime init callback runs, ctx is NULL: the options path and
     * the key path must reject deterministically without touching the renderer. */
    assert(!zcsr_light2d_module_set_render_options(1, 50, 0, 1));
    assert(!m->key(ZCSR_KEY_SPACE, m->user));

    /* Host-independent module initializer: resets state and initializes the
     * fixed 2.5D camera (engine math, no GL calls). */
    light2d_module_init();

    const float pitch0 = zcsr_light2d_module_get_pitch_deg();
    assert(pitch0 > 60.0f && pitch0 < 67.0f);

    assert(zcsr_light2d_module_set_scene(0, 100.0f));

    /* FOV maps to camera pitch; 120 deg maps to 54.4 deg after the demo formula. */
    assert(zcsr_light2d_module_set_fov_deg(120.0f));
    assert(near_deg(zcsr_light2d_module_get_pitch_deg(), 54.4f));

    /* Out-of-range FOV clamps to the 30..150 degree bounds before mapping. */
    assert(zcsr_light2d_module_set_fov_deg(10.0f));
    assert(near_deg(zcsr_light2d_module_get_pitch_deg(), 81.4f));
    assert(zcsr_light2d_module_set_fov_deg(200.0f));
    assert(near_deg(zcsr_light2d_module_get_pitch_deg(), 45.4f));

    printf("workspace_2d5: PASS\n");
    return 0;
}
