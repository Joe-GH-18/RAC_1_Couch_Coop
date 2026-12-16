#include <cmath>
#include <initializer_list>
#include <string>
#include <cstdio>
#include <cstdlib>

#include "../src/logic.h"

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

using namespace logic;

static bool near(float a, float b, float e = 1e-3f) { return std::fabs(a - b) < e; }
static bool near(Vec3 a, Vec3 b, float e = 1e-3f) { return near(a.x, b.x, e) && near(a.y, b.y, e) && near(a.z, b.z, e); }

int main() {
    SessionInput input;
    CHECK(input.step(false, true, false) == SessionAction::join);
    CHECK(input.step(false, true, false) == SessionAction::none);
    for (int i = 0; i < 119; ++i) CHECK(input.step(true, false, true) == SessionAction::none);
    CHECK(input.step(true, false, false) == SessionAction::none);
    for (int i = 0; i < 119; ++i) CHECK(input.step(true, false, true) == SessionAction::none);
    CHECK(input.step(true, false, true) == SessionAction::leave);
    CHECK(input.step(false, false, true) == SessionAction::none);
    CHECK(input.step(false, true, false) == SessionAction::join);

    for (int i = 0; i < 59; ++i) CHECK(input.step(true, false, false, true) == SessionAction::none);
    CHECK(input.step(true, false, false, true) == SessionAction::recall);
    CHECK(input.step(true, false, false, true) == SessionAction::none);
    // US-27: Start while Player 2 plays doesn't join or leave (it opens his pause menu in the mod).
    SessionInput playing;
    CHECK(playing.step(true, true, false) == SessionAction::none);

    // US-27: item names and the weapon wheel's slots (0 at the top, then clockwise).
    CHECK(std::string(item_name(10)) == "Bomb Glove" && std::string(item_name(15)) == "Blaster");
    CHECK(std::string(item_name(3)) == "Thruster-Pack" && std::string(item_name(-1)).empty() && std::string(item_name(99)).empty());
    CHECK(has_ammo(10) && has_ammo(15) && !has_ammo(8) && !has_ammo(3));
    float wx, wy;
    wheel_slot(0, wx, wy); CHECK(near(wx, 0) && near(wy, -1));
    wheel_slot(2, wx, wy); CHECK(near(wx, 1) && near(wy, 0));
    wheel_slot(4, wx, wy); CHECK(near(wx, 0) && near(wy, 1));
    wheel_slot(6, wx, wy); CHECK(near(wx, -1) && near(wy, 0));

    CHECK(health_upgraded(4, 4, 5) == 5 && health_upgraded(2, 4, 5) == 3 && health_upgraded(4, 5, 8) == 7);
    CHECK(health_upgraded(3, 4, 4) == 3 && health_upgraded(8, 4, 8) == 8);
    CHECK(health_after_fall(4) == 3 && health_after_fall(2) == 1);
    CHECK(health_after_fall(1) == 0 && health_after_fall(0) == 0);
    CHECK(!fell_out(60, 52, false));   // the arc of a jump over a gap
    CHECK(fell_out(60, 44, false) && !fell_out(60, 44, true));
    CHECK(!beyond_tether({0, 0, 0}, {3, 0, 4}, 5));
    CHECK(beyond_tether({0, 0, 0}, {3, 1, 4}, 5));
    CHECK(tether_limit(50, 1.8f) == 50 && near(tether_limit(1, 1.8f), 2.8f) && tether_limit(1, 0) == 1);   // BUG-15
    CHECK(!beyond_tether({0, 0, 0}, {0.95f, 1.5f, 0}, tether_limit(1, 1.78f)));

    CHECK(pickup_for_second(13, 4, 4) && pickup_for_second(16, 4, 4));
    CHECK(pickup_for_second(1134, 3, 4) && pickup_for_second(226, 4, 4));  // US-29: gold bolt, ammo
    CHECK(!pickup_for_second(500, 3, 4));   // a crate
    CHECK(pickup_for_second(806, 3, 4) && !pickup_for_second(806, 4, 4));
    CHECK(targets_players(577) && targets_players(580));
    CHECK(!targets_players(774) && !targets_players(1135));
    CHECK(nearer_second({3, 0, 0}, {0, 0, 0}, {4, 0, 0}));
    CHECK(!nearer_second({2, 0, 0}, {0, 0, 0}, {4, 0, 0}));
    CHECK(!nearer_second({2, 0, 0}, {0, 0, 0}, {3, 0, 4}));

    for (int cap : {4, 5, 8}) {
        for (int one = 1; one <= cap; ++one) {
            for (int two = 1; two <= cap; ++two) {
                for (int i = 0; i < cap; ++i) {
                    const auto cell = health_cell(i, cap, one, two);
                    const int first = 320 - cap * 20;
                    CHECK(cell.x == first + 40 * i);
                    CHECK(cell.source >= first && cell.source < first + cap * 40);
                    CHECK((!cell.dim && cell.source < first + 40 * one) == (i < two));
                    if (one == two) CHECK(!cell.dim && cell.x == cell.source);
                }
            }
        }
    }

    const auto side = split_layout(false, 720, 16.0f / 9);
    CHECK(side.width == 640 && side.height == 720);
    CHECK(side.panels[0].w == 256 && side.panels[1].x == 256 && side.panels[1].h == 448);
    CHECK(side.divider.x == 255.5f && side.divider.h == 448);
    const auto stacked = split_layout(true, 720, 16.0f / 9);
    CHECK(stacked.width == 1280 && stacked.height == 360);
    CHECK(stacked.panels[0].h == 224 && stacked.panels[1].y == 224 && stacked.panels[1].w == 512);
    CHECK(stacked.divider.y == 223.5f && stacked.divider.w == 512);
    CHECK(split_layout(false, 480, 4.0f / 3).width == 320);
    // Matching the window: each half exactly half of the picture's pixels.
    const auto fit = split_lines(0, 1920, 1080, 16.0f / 9);
    CHECK(fit.exact && fit.lines == 1080);
    CHECK(split_layout(false, fit.lines, 16.0f / 9).width == 960 && split_layout(false, fit.lines, 16.0f / 9).height == 1080);
    CHECK(split_layout(true, fit.lines, 16.0f / 9).width == 1920 && split_layout(true, fit.lines, 16.0f / 9).height == 540);
    CHECK(split_lines(0, 933, 700, 4.0f / 3).exact);
    CHECK(!split_lines(0, 640, 480, 16.0f / 9).exact && split_lines(0, 640, 480, 16.0f / 9).lines == 720);  // not the picture
    CHECK(!split_lines(0, 0, 0, 4.0f / 3).exact);
    CHECK(!split_lines(900, 1920, 1080, 16.0f / 9).exact && split_lines(900, 1920, 1080, 16.0f / 9).lines == 900);
    const auto wide = split_layout(true, 1440, 8);
    CHECK(wide.width == 4096 && wide.height == 256);

    CHECK(near(wrap(3 * kPi), kPi) || near(wrap(3 * kPi), -kPi));
    CHECK(near(wrap(-0.5f), -0.5f));

    // The camera sits behind and above where it looks.
    FollowCam c;
    c.yaw = 0; c.pitch = 0.3f;
    const Vec3 feet{10, 20, 30};
    const Vec3 eye = cam_eye(c, feet, 6);
    CHECK(eye.x < feet.x && near(eye.y, feet.y) && eye.z > feet.z + c.look_height);
    CHECK(near(std::sqrt(dot(eye - cam_target(c, feet), eye - cam_target(c, feet))), 6));

    // Right stick right turns it right (yaw down), up tilts it, clamped.
    { FollowCam k; CamInput in; in.stick_x = 1; cam_step(k, in); CHECK(k.yaw < 0); }
    { FollowCam k; CamInput in; in.stick_y = 1; for (int i = 0; i < 600; ++i) cam_step(k, in); CHECK(near(k.pitch, k.base_pitch + kPitchReach));
      in.stick_y = 0; for (int i = 0; i < 600; ++i) cam_step(k, in); CHECK(near(k.pitch, k.base_pitch)); }   // let go, it settles back
    // The turn speeds up as the game's spring does, and eases out when the stick is let go.
    { FollowCam k; CamInput in; in.stick_x = 1; cam_step(k, in); const float first = -k.yaw;
      for (int i = 0; i < 30; ++i) cam_step(k, in); const float y0 = k.yaw; cam_step(k, in); const float full = y0 - k.yaw;
      CHECK(first > 0 && full > 2 * first && near(full, in.spring.speed, 1e-3f));
      in.stick_x = 0; cam_step(k, in); const float y1 = k.yaw; cam_step(k, in); CHECK(y1 - k.yaw > 0 && y1 - k.yaw < full);
      for (int i = 0; i < 120; ++i) cam_step(k, in); const float y2 = k.yaw; cam_step(k, in); CHECK(near(k.yaw, y2)); }
    { FollowCam k; CamInput in; in.stick_x = 0.1f; cam_step(k, in); CHECK(k.yaw == 0); }   // dead zone

    // Between ticks: half way is half way, and a jump is a cut.
    { CamPose a{{0, 0, 0}, {{1, 0, 0}, {0, -1, 0}, {0, 0, 1}}}, b{{1, 0, 0}, {{0, 1, 0}, {1, 0, 0}, {0, 0, 1}}};
      const CamPose h = blend_pose(a, b, 0.5f);
      CHECK(near(h.eye.x, 0.5f) && near(h.b.forward.x, std::sqrt(0.5f)) && near(h.b.forward.y, std::sqrt(0.5f)));
      CHECK(near(dot(h.b.forward, h.b.right), 0) && near(dot(h.b.up, h.b.right), 0) && near(h.b.up.z, 1));
      CHECK(camera_cut(a, b));   // a quarter turn in a tick
      CamPose c = a; c.eye = {0.2f, 0, 0}; CHECK(!camera_cut(a, c)); c.eye = {4, 0, 0}; CHECK(!camera_cut(a, c)); c.eye = {9, 0, 0}; CHECK(camera_cut(a, c));   // the port's 8 units
      const Vec3 pace{8.5f, 0, 0}; CHECK(!camera_cut(a, c, &pace)); }   // far, but at the pace it kept: a fast flight

    // It trails him as he runs, keeps its height when he jumps and follows a fall at once.
    { FollowCam k; cam_follow(k, {0, 0, 0}, true);
      for (int i = 1; i <= 40; ++i) cam_follow(k, {0.1f * i, 0, 0}, true);
      CHECK(k.focus.x < 4.0f - 0.8f && k.focus.x > 4.0f - 1.3f);   // about a metre behind
      for (int i = 0; i < 60; ++i) cam_follow(k, {4, 0, 0}, true); CHECK(near(k.focus.x, 4, 0.02f));
      for (int i = 1; i < 30; ++i) cam_follow(k, {4, 0, 1.4f * std::sin(kPi * i / 30)}, false);
      CHECK(near(k.focus.z, 0, 0.05f));   // the jump left it where it was
      for (int i = 1; i <= 30; ++i) cam_follow(k, {4, 0, -0.3f * i}, false); CHECK(k.focus.z < -3.0f);   // a fall
      { FollowCam u = k; for (int i = 0; i < 60; ++i) cam_follow(u, {4, 0, -9}, true); CHECK(near(u.focus.z, -9, 0.05f)); }   // landed
      FollowCam t = k; cam_follow(t, {40, 0, 0}, true); CHECK(near(t.focus.x, 40)); }   // a teleport

    {   // US-26: the springy rope
        const Vec3 a{0, 0, 0};
        CHECK(rope_spring(a, {5, 0, 0}, -1, 15, 0.04f, 0.25f, 0.3f).total == 0);   // slack
        const RopePull p = rope_spring(a, {17, 0, 0}, 17, 15, 0.04f, 0.25f, 0.3f);    // 2 m past, still
        CHECK(near(p.total, 0.08f) && near(p.dir.x, -1) && near(p.stretch, 2));
        CHECK(near(rope_spring(a, {17, 0, 0}, 16.9f, 15, 0.04f, 0.25f, 0.3f).total, 0.105f));   // moving apart
        CHECK(near(rope_spring(a, {40, 0, 0}, 40, 15, 0.04f, 0.25f, 0.3f).total, 0.3f));   // at most
        CHECK(near(rope_spring(a, {15.01f, 0, 0}, 15.01f, 15, 2.0f, 0, 1).total, 0.01f));    // never past the length
        CHECK(rope_spring(a, {0, 0, -20}, -1, 15, 0.04f, 0.25f, 0.3f).total == 0);          // straight below
        CHECK(rope_spring(a, {10, 0, -20}, -1, 15, 0.04f, 0.25f, 0.3f).total == 0);         // fallen: not stretched
        // Player 2 runs straight out at Ratchet's 0.1 m a tick for 5 s, Player 1 stands, then he lets go.
        Vec3 one{0, 0, 0}, two{14, 0, 0};
        float last = -1, most = 0, before = 0;
        for (int t = 0; t < 600; ++t) {
            if (t < 300) two.x += 0.1f;
            const RopePull r = rope_spring(one, two, last, 15, rope_stiffness(1), 0.25f, 0.3f);
            two = two + r.dir * (r.total / 2);
            one = one - r.dir * (r.total / 2);
            const float d = two.x - one.x;
            last = d;
            if (t < 300) most = std::fmax(most, d - 15);
            if (t == 299) before = one.x;
            if (t >= 300) CHECK(d >= 15 - 1e-3f);            // no bounce through slack
            if (t == 300 + 120) CHECK(d - 15 < 0.1f);         // settled within 2 s
        }
        CHECK(most > 1.5f && most < 3.0f);                    // he leans out about 2.5 m at medium
        CHECK(before > 0.5f);                                 // and drags Player 1 along: both feel it
        CHECK(rope_stiffness(0) < rope_stiffness(1) && rope_stiffness(1) < rope_stiffness(2));
    }
    CHECK(rope_sag(15, 15) == 0 && rope_sag(20, 15) == 0 && rope_sag(12, 15) > 1 && rope_sag(2, 15, 2.5f) <= 2.5f);
    { const Vec3 m = rope_point({0, 0, 1}, {10, 0, 1}, 2, 0.5f); CHECK(near(m.x, 5) && near(m.z, -1)); }

    // Running to the left swings it towards his direction, slowly; running at it does not.
    { FollowCam k; CamInput in; in.moved = {0, 0.2f, 0}; cam_step(k, in); CHECK(k.yaw > 0 && k.yaw < 0.05f);
      for (int i = 0; i < 600; ++i) cam_step(k, in); CHECK(near(k.yaw, kPi / 2, 1e-2f)); }
    { FollowCam k; CamInput in; in.moved = {-0.2f, 0, 0}; cam_step(k, in); CHECK(k.yaw == 0); }

    // Axes: right-handed level, looking along +x: right is -y, up is +z.
    { FollowCam k; k.pitch = 0; const Basis b = cam_basis(k, 1);
      CHECK(near(b.forward, {1, 0, 0}) && near(b.right, {0, -1, 0}) && near(b.up, {0, 0, 1})); }
    CHECK(handedness({1, 0, 0}, {0, 1, 0}, {0, 0, 1}) == 1.0f);
    CHECK(handedness({1, 0, 0}, {0, -1, 0}, {0, 0, 1}) == -1.0f);

    // Relative view: the same camera is the identity.
    { FollowCam k; k.yaw = 0.7f; k.pitch = 0.2f; const Basis b = cam_basis(k, 1);
      const RelView r = relative_view({1, 2, 3}, b, {1, 2, 3}, b);
      CHECK(near(r.position[0], 0) && near(r.position[1], 0) && near(r.position[2], 0));
      CHECK(near(std::fabs(r.orientation[3]), 1)); }

    // Moved right and turned: the quaternion takes view-space axes to his, seen from the game's camera.
    { FollowCam a; a.yaw = 0.3f; a.pitch = 0.1f; FollowCam b2 = a; b2.yaw = 1.4f; b2.pitch = 0.5f;
      const Basis A = cam_basis(a, 1), B = cam_basis(b2, 1);
      const Vec3 e1{0, 0, 0}; const Vec3 e2 = A.right * 4.0f;
      const RelView r = relative_view(e1, A, e2, B);
      CHECK(near(r.position[0], 4) && near(r.position[1], 0) && near(r.position[2], 0));
      // view-space -z (straight ahead) rotated is his forward, in A's view space.
      const Vec3 f = rotate(r.orientation, {0, 0, -1});
      CHECK(near(f, {dot(B.forward, A.right), dot(B.forward, A.up), -dot(B.forward, A.forward)}));
      const Vec3 u = rotate(r.orientation, {0, 1, 0});
      CHECK(near(u, {dot(B.up, A.right), dot(B.up, A.up), -dot(B.up, A.forward)})); }

    std::puts("logic ok");
    // US-38: the sections Player 2 sits out
    CHECK(section(0, 0, 0, false) == Section::foot);
    CHECK(section(87, 1, 0, false) == Section::clank);
    CHECK(section(0, 2, 0, false) == Section::giant_clank);
    CHECK(section(634, 3, 0, true) == Section::foot);
    CHECK(section(634, 3, 0, false) == Section::other_hero);
    CHECK(section(0, 0, 50, false) == Section::ship);
    CHECK(section(0, 0, 108, false) == Section::hoverboard);
    CHECK(section(0, 0, 63, false) == Section::foot);   // the Magneboots' walk
    return 0;
}
