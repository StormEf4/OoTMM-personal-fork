/*
 * Fork: Chaos Mode's effect packs: what each pack has of its own for the
 * shared helpers (chaos_pack.h): the Chaos module's ChaosCore, kept by its
 * init entry point (Pack_LibInit), and the jumps to the helpers. Each pack's
 * main file includes this once.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
const ChaosCore* gPackCore;

/* The helpers of chaos_lib.h and chaos_3d.h, by name. Each is five
 * instructions, once a pack (the linker drops those it doesn't use), instead
 * of the same lookup at every call: a pack is some 10% smaller. A helper new
 * in ChaosPackLib needs its line here */
#define PACK_CALL __attribute__((noinline))

PACK_CALL int Pack_Running(int effect) { return PACK_LIB->running(effect); }
PACK_CALL ChaosSlot* Pack_Slot(int effect) { return PACK_LIB->slot(effect); }
PACK_CALL int Pack_Rand(int n) { return PACK_LIB->rand(n); }
PACK_CALL f32 Pack_RandF(f32 min, f32 max) { return PACK_LIB->randF(min, max); }
PACK_CALL void Pack_End(int effect) { PACK_LIB->end(effect); }
PACK_CALL void Pack_Explode(PlayState* play, const Vec3f* pos) { PACK_LIB->explode(play, pos); }
PACK_CALL Actor* Pack_Arrow(PlayState* play, const Vec3f* pos, s16 pitch, s16 yaw, s16 params) { return PACK_LIB->arrow(play, pos, pitch, yaw, params); }
PACK_CALL Actor* Pack_Enemies(PlayState* play) { return PACK_LIB->enemies(play); }
PACK_CALL int Pack_LiveEnemy(Actor* actor) { return PACK_LIB->liveEnemy(actor); }
PACK_CALL int Pack_EnemyCount(PlayState* play) { return PACK_LIB->enemyCount(play); }
PACK_CALL int Pack_PeopleCount(PlayState* play) { return PACK_LIB->peopleCount(play); }
PACK_CALL int Pack_Person(Actor* actor) { return PACK_LIB->person(actor); }
PACK_CALL void Pack_Trip(PlayState* play, Player* link) { PACK_LIB->trip(play, link); }
PACK_CALL void Pack_Hurt(PlayState* play, Player* link, s16 damage, int zap) { PACK_LIB->hurt(play, link, damage, zap); }
PACK_CALL void Pack_Heal(s16 amount) { PACK_LIB->heal(amount); }
PACK_CALL void Pack_SetHealth(s16 health) { PACK_LIB->setHealth(health); }
PACK_CALL void Pack_AddRupees(s16 n) { PACK_LIB->addRupees(n); }
PACK_CALL void Pack_Voice(Player* link, u16 sfx) { PACK_LIB->voice(link, sfx); }
PACK_CALL int Pack_Standing(Player* link) { return PACK_LIB->standing(link); }
PACK_CALL int Pack_Free(Player* link) { return PACK_LIB->free(link); }
PACK_CALL f32 Pack_Floor(PlayState* play, const Vec3f* pos) { return PACK_LIB->floor(play, pos); }
PACK_CALL void Pack_FreezeAll(PlayState* play, u8 frames, int link) { PACK_LIB->freezeAll(play, frames, link); }
PACK_CALL void Pack_Blast(PlayState* play, const Vec3f* pos) { PACK_LIB->blast(play, pos); }
PACK_CALL int Pack_Project(PlayState* play, const Vec3f* pos, f32* x, f32* y, f32* w) { return PACK_LIB->project(play, pos, x, y, w); }
PACK_CALL int Pack_Room(Gfx** dl, int commands) { return PACK_LIB->room(dl, commands); }
PACK_CALL void Pack_Color(Gfx** dl, u32 rgba) { PACK_LIB->color(dl, rgba); }
PACK_CALL void Pack_Rect(Gfx** dl, int x0, int y0, int x1, int y1, u32 rgba) { PACK_LIB->rect(dl, x0, y0, x1, y1, rgba); }
PACK_CALL void Pack_Circle(Gfx** dl, int cx, int cy, int r, u32 rgba) { PACK_LIB->circle(dl, cx, cy, r, rgba); }
PACK_CALL void Pack_Ring(Gfx** dl, int cx, int cy, int r, int thick, u32 rgba) { PACK_LIB->ring(dl, cx, cy, r, thick, rgba); }
PACK_CALL void Pack_Text(Gfx** dl, int x, int y, const char* str, u32 rgba) { PACK_LIB->text(dl, x, y, str, rgba); }
PACK_CALL void Pack_TextBig(Gfx** dl, int x, int y, const char* str, u32 rgba, int scale) { PACK_LIB->textBig(dl, x, y, str, rgba, scale); }
PACK_CALL void Pack_TextCentered(Gfx** dl, int cx, int y, const char* str, u32 rgba) { PACK_LIB->textCentered(dl, cx, y, str, rgba); }
PACK_CALL void Pack_Box(Gfx** dl, int x0, int y0, int x1, int y1, u32 fill, u32 border) { PACK_LIB->box(dl, x0, y0, x1, y1, fill, border); }
PACK_CALL int Pack_TextWidth(const char* str) { return PACK_LIB->textWidth(str); }
PACK_CALL void Pack_Particle(const Vec3f* pos, const Vec3f* vel, u8 kind, u8 life, u32 rgba) { PACK_LIB->particle(pos, vel, kind, life, rgba); }
PACK_CALL void Pack_Confetti(const Vec3f* pos, int count, f32 speed) { PACK_LIB->confetti(pos, count, speed); }
PACK_CALL void Pack_FloatText(const Vec3f* pos, const char* text, u32 rgba, u8 big) { PACK_LIB->floatText(pos, text, rgba, big); }
PACK_CALL int Pack_Rolling(Player* link) { return PACK_LIB->rolling(link); }
PACK_CALL void K3_Begin(PlayState* play, int xlu) { PACK_LIB->k3Begin(play, xlu); }
PACK_CALL void K3_Glow(int on) { PACK_LIB->k3Glow(on); }
PACK_CALL void K3_Shape(int shape, u32 rgba) { PACK_LIB->k3Shape(shape, rgba); }
PACK_CALL void K3_Frame(MtxF* out, const Vec3f* pos, s16 pitch, s16 yaw, s16 roll, f32 scale) { PACK_LIB->k3Frame(out, pos, pitch, yaw, roll, scale); }
PACK_CALL void K3_LimbFrame(MtxF* out, Vec3f* pos, Vec3s* rot) { PACK_LIB->k3LimbFrame(out, pos, rot); }
PACK_CALL void K3_Part(int shape, const MtxF* f, f32 x, f32 y, f32 z, f32 w, f32 h, f32 d, u32 rgba) { PACK_LIB->k3Part(shape, f, x, y, z, w, h, d, rgba); }
PACK_CALL void K3_PartR(int shape, const MtxF* f, f32 x, f32 y, f32 z, s16 rx, s16 ry, s16 rz, f32 w, f32 h, f32 d, u32 rgba) { PACK_LIB->k3PartR(shape, f, x, y, z, rx, ry, rz, w, h, d, rgba); }
PACK_CALL void K3_Beam(const Vec3f* a, const Vec3f* b, f32 thick, u32 rgba) { PACK_LIB->k3Beam(a, b, thick, rgba); }
PACK_CALL void K3_At(int shape, const Vec3f* pos, f32 size, u32 rgba) { PACK_LIB->k3At(shape, pos, size, rgba); }
PACK_CALL void K3_Cucco(const MtxF* f, s16 flap, u32 body) { PACK_LIB->k3Cucco(f, flap, body); }
PACK_CALL void K3_Tint(PlayState* play, u8 r, u8 g, u8 b, s16 far, const Lights1* lights) { PACK_LIB->k3Tint(play, r, g, b, far, lights); }
PACK_CALL void K3_TintEnd(PlayState* play) { PACK_LIB->k3TintEnd(play); }
PACK_CALL void Pack_Push(f32 x, f32 z) { PACK_LIB->push(x, z); }
PACK_CALL u32 Art_Shade(u32 rgba, f32 amount) { return PACK_LIB->artShade(rgba, amount); }
PACK_CALL void Art_Fill(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, u32 rgba) { PACK_LIB->artFill(dl, x0, y0, x1, y1, rgba); }
PACK_CALL void Art_Gradient(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, u32 top, u32 bottom) { PACK_LIB->artGradient(dl, x0, y0, x1, y1, top, bottom); }
PACK_CALL void Art_Circle(Gfx** dl, f32 cx, f32 cy, f32 r, u32 rgba) { PACK_LIB->artCircle(dl, cx, cy, r, rgba); }
PACK_CALL void Art_Ring(Gfx** dl, f32 cx, f32 cy, f32 r, f32 thick, u32 rgba) { PACK_LIB->artRing(dl, cx, cy, r, thick, rgba); }
PACK_CALL void Art_Glow(Gfx** dl, f32 cx, f32 cy, f32 r, u32 rgba) { PACK_LIB->artGlow(dl, cx, cy, r, rgba); }
PACK_CALL void Art_Icon(Gfx** dl, int kind, f32 cx, f32 cy, f32 r, u32 rgba) { PACK_LIB->artIcon(dl, kind, cx, cy, r, rgba); }
PACK_CALL void Art_Panel(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, u32 top, u32 bottom, u32 border) { PACK_LIB->artPanel(dl, x0, y0, x1, y1, top, bottom, border); }
PACK_CALL void Art_Bar(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, f32 fill, u32 rgba) { PACK_LIB->artBar(dl, x0, y0, x1, y1, fill, rgba); }
PACK_CALL void Art_Picture(Gfx** dl, const void* tex, int fmt, int siz, int tw, int th, f32 x, f32 y, f32 w, f32 h, u32 rgba) { PACK_LIB->artPicture(dl, tex, fmt, siz, tw, th, x, y, w, h, rgba); }
PACK_CALL void Art_Text(Gfx** dl, f32 x, f32 y, const char* str, u32 rgba, f32 size, int style) { PACK_LIB->artText(dl, x, y, str, rgba, size, style); }
PACK_CALL f32 Art_TextWidth(const char* str, f32 size) { return PACK_LIB->artTextWidth(str, size); }
PACK_CALL const u8* Art_Texture(int kind) { return PACK_LIB->artTexture(kind); }
PACK_CALL void Art_Vignette(Gfx** dl, f32 reach, u32 rgba) { PACK_LIB->artVignette(dl, reach, rgba); }
PACK_CALL void Art_Badge(Gfx** dl, int kind, f32 cx, f32 cy, f32 r, u32 rgba) { PACK_LIB->artBadge(dl, kind, cx, cy, r, rgba); }
PACK_CALL void Art_Oval(Gfx** dl, f32 cx, f32 cy, f32 rx, f32 ry, u32 rgba) { PACK_LIB->artOval(dl, cx, cy, rx, ry, rgba); }
PACK_CALL void Art_Spot(Gfx** dl, f32 cx, f32 cy, f32 hw, f32 hh, u32 rgba) { PACK_LIB->artSpot(dl, cx, cy, hw, hh, rgba); }
PACK_CALL void Art_Pieces(Gfx** dl, const ArtPiece* p, int count, f32 cx, f32 cy, f32 k) { PACK_LIB->artPieces(dl, p, count, cx, cy, k); }
PACK_CALL void Art_Line(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, f32 thick, u32 rgba) { PACK_LIB->artLine(dl, x0, y0, x1, y1, thick, rgba); }
PACK_CALL void Art_Triangle(Gfx** dl, f32 x, f32 y, f32 w, f32 h, u32 rgba) { PACK_LIB->artTriangle(dl, x, y, w, h, rgba); }
PACK_CALL void Pack_HideHud(PlayState* play) { PACK_LIB->hideHud(play); }
PACK_CALL void Pack_FullScreen(PlayState* play) { PACK_LIB->fullScreen(play); }
PACK_CALL void Art_Center(Gfx** dl, f32 y, const char* str, u32 rgba, f32 size, int style) { PACK_LIB->artCenter(dl, y, str, rgba, size, style); }
PACK_CALL void Art_Bubble(Gfx** dl, f32 cx, f32 bottom, const char* text, u32 fill, u32 ink) { PACK_LIB->artBubble(dl, cx, bottom, text, fill, ink); }
PACK_CALL void Art_Banner(Gfx** dl, const char* text, u32 rgba, int left) { PACK_LIB->artBanner(dl, text, rgba, left); }
PACK_CALL void K3_Bomb(const MtxF* f, int hot) { PACK_LIB->k3Bomb(f, hot); }
PACK_CALL void Art_Glyph(Gfx** dl, int glyph, f32 cx, f32 cy, f32 r, u32 rgba) { PACK_LIB->artGlyph(dl, glyph, cx, cy, r, rgba); }
PACK_CALL void Art_Flow(Gfx** dl, int kind, f32 x0, f32 y0, f32 x1, f32 y1, f32 s, f32 t, f32 zoom, u32 rgba) { PACK_LIB->artFlow(dl, kind, x0, y0, x1, y1, s, t, zoom, rgba); }
PACK_CALL void K3_Halo(const Vec3f* pos, f32 size, u32 rgba) { PACK_LIB->k3Halo(pos, size, rgba); }
PACK_CALL void K3_Model(int model, const MtxF* f, u32 rgba) { PACK_LIB->k3Model(model, f, rgba); }
PACK_CALL void K3_ModelR(int model, const MtxF* f, f32 x, f32 y, f32 z, s16 rx, s16 ry, s16 rz, f32 sx, f32 sy, f32 sz, u32 rgba) { PACK_LIB->k3ModelR(model, f, x, y, z, rx, ry, rz, sx, sy, sz, rgba); }
PACK_CALL void Pack_Sign(const Actor* on, int kind, f32 size, s16 yaw, u32 dark, u32 light) { PACK_LIB->sign(on, kind, size, yaw, dark, light); }
PACK_CALL void Pack_SignAir(int picture, int count, f32 vx, f32 vy, f32 vz, u32 rgba) { PACK_LIB->signAir(picture, count, vx, vy, vz, rgba); }
PACK_CALL void Pack_SignButtons(u16 buttons) { PACK_LIB->signButtons(buttons); }
PACK_CALL void Pack_SignTable(PlayState* play, const SignRow* rows, int count) { PACK_LIB->signTable(play, rows, count); }
PACK_CALL void Pack_Burst(const Vec3f* pos, int kind, int count, f32 speed, u32 rgba) { PACK_LIB->burst(pos, kind, count, speed, rgba); }
PACK_CALL void Pack_Note(PlayState* play, const char* text, u32 rgba) { PACK_LIB->note(play, text, rgba); }
PACK_CALL void Pack_SignAt(const Vec3f* pos, int kind, f32 size, s16 yaw, u32 dark, u32 light) { PACK_LIB->signAt(pos, kind, size, yaw, dark, light); }
PACK_CALL void Pack_SignEnemies(PlayState* play, int kind, u32 dark, u32 light) { PACK_LIB->signEnemies(play, kind, dark, light); }
PACK_CALL void Pack_Camera(PlayState* play, const Vec3f* at, Vec3f* eye, int swing) { PACK_LIB->camera(play, at, eye, swing); }
PACK_CALL void Pack_Mono(u32 rgba, u8 gain) { PACK_LIB->mono(rgba, gain); }
