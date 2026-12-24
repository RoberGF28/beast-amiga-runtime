#include "pictures.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "stb_image.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

// Mean colour of every 16 x 16 pixels of the original pictures, in hex: only enough to know them by.
static const int CW = 20, CH = 13, W = CW * 16, H = CH * 16;
static const char OWL[] =
    "0505050F10140A0B0E12131616161908080A0E0F120E0F130B0C0E0707070B0B0D1212140B0B0C1313170C0D0E0B0B0D0000000F10130C0C0E000000"
    "00000044455633384726293142434E484958595A71373B4E3D40533E42534F53692D2A342323272A2D363A3B4546485921222522252D373740000000"
    "09090A5E59633D3C3F6E69727B73817A6D879384A38A829176727A39353E28242B544D5A474549716C7579727F3330364341456D687179727F040404"
    "0000000000000000000000000000004A41529E8DAF675974958F9B2F28361512181F1B2418171A030303000000000000000000000000000000000000"
    "00000000000000000000000000000000000070647C88779975658549444E2625261B1A1B1A161D000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000003F37478171928675964F42580000000000001A171E000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000001B181E110E1471608131293800000000000019161C000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000241F283A2F446858770302040000000101022E263508060A000000000000000000000000000000000000"
    "0000000000000000000000000000000000000E0C1027202E5F536B08070A000000383046B7ACC6625770060509000000000000000000000000000000"
    "00000000000000000000000000000000000000000008070A1B181F201C241A161D504566695C727967840E0D1A000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000001514293A3A652A2848020103000000000000000000000000000000"
    "0000000000000000000000000303031E202722262F181A1F0C0C0D1A1B211A1C231A1C231E20291D1F24111216000000000000000000000000000000"
    "000000000000000000000000010101201D232F2B353E394325232634303837323B2E2B321B191E29272B29262D000000000000000000000000000000";
static const char REFLECTIONS[] =
    "000000190A0A361414150707060303311212381616230D0D2D1111290F0F1E0B0C250C0C240E0E180A0A391515321313210D0D210C0C010101010102"
    "010202381515511C1C371516240E0F4117174B1C1D2F0F104F1E1E521C1D3E16172810113C15155A22235721212F0F10532020290E0F010102030405"
    "0605051F170A0706040203040203040102030202020203041C0C0D240E0F0D0607020203010203020304020304030406010202010202020204010203"
    "0A08053A290F110D05050609040508020304020204020305451C1D481D1E351415020203030406010102020204090B0F020203050506020203010102"
    "0A0D140B0E150A0D140B0F1705070A070A100B0F180A0D1505070C080C15090C1304060B090C14080D16070B14090D1505070B040505020304010101"
    "27355129364F27334B24304719202F202A3F232E432B3445333A49434B5B3A404E1A1C223B3C431D20293A3B41454343383635030407060910020305"
    "3E3E40514D4B504C4959524C2E2924645B53514A4351483D584C3D120F0B4D463F6E645A645B526A61562A2520302C2A2F323B1A273F384969080A0D"
    "81716152494006060749433B6F665D74695D847A6F7B7267433D3500000038312850473D2C272110141E233048223252293A5C404F6E38445C06080B"
    "6B6359302C2700000025201B443E38695B4E5F554A3C332639302524211F2229370A0F191B28442031522C3D5F32436536415933405845464F505058"
    "50525B3236420811221D222E262A3526272C2D303A1B2336121E3613203B1926402233542233552A3B5D5B6C8E1F283A444E63979394AAA29C7A777A"
    "1122441122441122441122441122441122441122441122441122441122442536584A5B7D47587A18243C53648522262F7B7A82AA9F96938C8AA8A3A0"
    "11203F11203F11203F11203F11203F11203F11203F11203F11203F11203F17284A4C5D7F39445C0D10172A3449938B88B0A59CAEA49A969291ABA29C"
    "10203F10203F10203F10203F10203F10203F10203F10203F10203F0E1C380F192E495978374359020305343742D8C8B7C6B7AAD5C6B8646671817F84";
static const char LANDSCAPE[] =
    "280F11240B0B3D1210581C1367211360221742171643211F3413124014144E18133814133915173714154B1A183314172A0F122910152F161A2F1E1F"
    "5B1E1E4F17176C1C1A90281E8D2720A432248F2D27532928341111561A19582D2B431D1B6B23257B29279738339636338031388C393E8741475D3C38"
    "8A26204E16165F14145914146D1A1681241CA4382D9C54495827272F19173F1C1C3B1516803B32932D29C76752BF604DA3453C943B3A71484452302C"
    "48171672221E681E1B7A2B22B5432FA1382BA4372A9E33287E2F2B3314135120234D2321B86E5D994239CA755FC4826EB1665993414199675B502927"
    "8B3F36BC7662A36755B15F4C793C34402321341B19A477676A3B37653A335D3732674037C38E78B37868AE6E60BE7663B37768A8685D69483FA7695D"
    "915E51C5806995584967433F633A375C30300B08072E16184429266E363152181687312B6F2B275A211F5819196E1F1E7B27277E4D48491F21824C4B"
    "9D4C3F6D232286473F744F4A947167765C521505040D04042E0D0C6D1A1788211C841F1C7F1F1E7821206720206B23247432316B4C4244181A381315"
    "9D362B93382D6D423B96776F5C312F2D1312721C186317166316164A151578251C7B23208F231E752020521D1D431616774D45422A24200303190202"
    "CB8267B978629D6051593F3A5D2B2B672D2B7B221F7325228F211B891E1B81201D6E201F74201F591D1D280A0A1601011C05053C201C3E2621190202"
    "D58C71AD75649C6C5E7F564D8B423A592F2B8D3B32751C1B8D1F1A96221B8F221D78201E992A216B22215B372F563B34492F295A4039675246190202"
    "A3362A8733307D5149723B368F2D245319176F2E2A7B2924901F19A2291DB73520A92F20962720812E272E1716300B0B3D121448171A42161B3C161A"
    "94342B922B235F2D294F2C285B1D1B80251F5C18173C1312501816622222962A1E78201AA42E21912A223A1A184C2D2A642E3187393AAC60578D4044"
    "9C332A892723A034284C2E292C0E0B541B177E2B239C3023CF402383291B4B1411A43423943C2F774E43964A3F694F4736201E763E37A44E48AF594F";
static const char BEAST[] =
    "030203000000000000000000010101221B22191519000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "130E13020102000000000000181318372937716071251E25000000000000000000000000000000000000000000000000000000000000000000000000"
    "0906093B2F3B030203100B104031404C3B4C4A1E236E5D6E000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000003E303E5E4E5E645364401D264A35454C2C37695260584858100D100000000000000000002018202A222A3D303D1C151C0B080B080508000000"
    "000000110C113D2C3B5C4A5A75566248252E584657604C5C5645565444542F252F382D382319232C1E2C6656665746574636462B222B241B24000000"
    "010101252D1D302E2B3629274C333E7B6A7B564A533F3A3A42313E4D3D4B51454F3C2C3C2C1E2B2D2A2753445243344341383D554853584B58060805"
    "020301222A19232C1B3630314753393A3336373825332E2F4C414A433443464C3C1C131C23261D241E213F413751444F3A3C324A523E43473A181B14"
    "0000000A0C07393B322A1F2956644733312D47493F4537445344534C3F4C3A442E150C15393B302D262B3A36364B4E423C3B363A3F304D404D100D10"
    "0303031E1F1942523248563A332E2D2B1C2B4047353F483240363E3D353A3B4131514B5135382D3C433146513A5241524F3C4C323729514051080508"
    "281C28251925313429261E244350341F1E1A3035262A24283429332E35252D37231B20153F343E3B2D3B4A49445948594839482C2D25362C36000000"
    "4D3C4D3727372B26261F121F4C583E21251A2729210B070B4E3E4E333D280000000F110B564556382A383634314B404B2722272D2E28050405000000"
    "3A293A291A2817121524281E21261B0F090E29321F0506033F393F282C24000000090B06080508302F2F4345413131310A0A0A0A0D07000000000000"
    "20161E0E0F0B161811151113120912140A14120B111A1E140708060E0E0E0000000304020000000A0C090A0A0A000000000000030402000000000000";
static const char SWAMP[] =
    "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000170A0A1B0E0E180B0B170A0A170A0A180B0B190C0C1B0F0F1B0F0F180B0B150808160A0A190C0C140707000000000000000000"
    "000000000000000000643131612E2E5B28286633336431316734346E3B3B7441417C4949723F3F6633335C2929673434612E2E000000000000000000"
    "000000000000000000511E1E602D2D7542427C4949713E3E6C3939764343814E4E824F4F7C49496E3B3B713E3E622F2F633030000000000000000000"
    "000000000000000000572424744141885555814E4E6E3B3B6B38388754548F5C5C8855557845457F4C4C8B58586F3C3C521F1F000000000000000000"
    "000000000000000000633030804D4D9865659360608754546C39398D5A5A905D5D9663638451517D4A4A8A5757723F3F5A2727000000000000000000"
    "0000000000000000005523236C39396F3C3C703D3D6D3A3A6532326532326C3939703D3D703D3D643232633232703E3E612F2F000000000000000000"
    "0000000000000000004E201F5F36326B413D6540396735346633337643437A4747855252804D4D703D3D6A3737612E2E4B1B1B000000000000000000"
    "0000000000000000004A1F1E492F22422B2157352D65423A5F2D2C7744447E4B4B804D4D6F3C3C723F3F804D4D622F2F431616000000000000000000"
    "000000000000000000030101030101040202050202050202060303080404080505080505070404070404070404050202040101000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000";
static const char WELL[] =
    "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000001313131212121212121111110F0F0F0E0E0E120F0D14120F0E0E0E0E0E0E111111111111121212131313000000000000000000"
    "0000000000000000004B4B4B4747474545453F3F3F3838383131313D352D3E362F313131373737404040444444494949494949000000000000000000"
    "0000000000000000004A4A4A49433D47423D413E3C3535352727272C27212B25202626263434343B3B3B4444444747474C4C4C000000000000000000"
    "0000000000000000004A4948434240453E38403B3737322D1E1C1B0C09070907051A1A1A3232323E3E3E4444444A4A4A4D4D4D000000000000000000"
    "0000000000000000004D4D4D45454546463A3E383237343121201F0303030303031E1E1E343434404040474747454545484848000000000000000000"
    "00000000000000000053584E43463C4045354347373D3F3631332F2222222121213232323F3F3F4646464545454B4B4B5B5B5B000000000000000000"
    "000000000000000000575F4D4D554544483E484A4545484142453D3E3E3D3D3D3D4343434848484646464747475A5A5A656565000000000000000000"
    "000000000000000000565B516A6A6A5A5A5A4B4B4B4A4A4A4949494848484747474B4B4B4949494D4D4D5B5B5B6D6D6D5C6057000000000000000000"
    "000000000000000000040503070707070707060606050505050505050505050505050505050505060606070707070707040503000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000";
static const char BONES[] =
    "2A22082A22082A22082A22082A22082A22082A22082A22082A22082A22082A22082A22082A22082A22082A22082A22082A22082A22082A22082A2208"
    "554411564512554411564512564512554411554411554411554411564512554411554411554411564512564512564512564512564512564512564512"
    "5847145B4A175847145948155746135544115544115544115847145847145645125544115544115847145A49165746135847145A49165C4B18594815"
    "5847145E4C1A604F1C5A49165C4B185544115544115544115C4B1862511E5A49165544115544115847145847145F4E1B5F4E1B5D4C195847145C4B18"
    "5B4A175F4E1B5948155746135746135544115443105948155746135E4D1A5948155544115544115544115B4A1763521F5E4C1A5F4E1B655421665522"
    "5645126655226958255D4C1951400D4D3C094C3B084F3E0B53420F5A491662511E56451255441155441164532064532062511E695825665522695825"
    "503F0C6857245544114534014C3B084E3D0A52410E6453205B4A1769582571602D5B4A175544115544116958256150206857256A59266554226A5931"
    "4433004534014F3E0B5A491652410E5443105443105A49166C5B285F4E1B705F2C61501D5544115645126B5A396F5E367160386857336F5E49746350"
    "4534015544117665325C4B185443105443105C4B1865542172612E7968355B4A1755441155441167563656452A6C5B3C71604671604B6B5A3F665535"
    "4433015F4E1E7D6C395847145544115544116B5A276C5B2873622F87764386754263521F6857316251405F4E3B7160416C5B3B6453316E5D3F675623"
    "3F2E004C3B0C7A693655441155441155441173622F6756236F5E2B8E7D4A8A7946806F3D74584551402F110A036A59437463405140156251373B2A00"
    "3221003C2B00493805503F0C55441155441172612E7B6A376756238978458473407E6D4F524131392A1A271C1059493360503635240156452D332200"
    "221100291800301F003322003D2C024938064F3E0B53420F584714584714615024544432261B10110A01271B083125174C3C2C3120014D3C27322100";
static const char* const LOOKS[Pictures::COUNT] = {OWL, REFLECTIONS, LANDSCAPE, BEAST, SWAMP, WELL, BONES};
const char* const Pictures::FILES[COUNT] = {"presents.jpg", "reflections.jpg", "landscape.jpg", "beast.jpg", "swamp.jpg", "well.jpg", "bones.jpg"};

// Where the original writes over a picture (its own 320 x 200 pixels), and how far down, in its
// lines, that goes in the new one. The swamp fills the width there, so its text moves down a bit.
struct Live { int x0, y0, x1, y1, down; };
static const Live LIVE[Pictures::COUNT] = {{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {128, 0, 320, 48, 0}, {0, 140, 320, 200, 0}, {0, 168, 320, 200, 0}, {0, 0, 0, 0, 0}};
static const int GAME_ROW = 8;                                          // the pictures begin here in what update() gets

bool Pictures::load(int n, const std::vector<uint8_t>& jpeg) {
    int c;
    Image& i = img[n];
    uint8_t* p = jpeg.empty() ? nullptr : stbi_load_from_memory(jpeg.data(), int(jpeg.size()), &i.w, &i.h, &c, 3);
    if (!p) return false;
    i.rgb.assign(p, p + size_t(i.w) * i.h * 3);
    stbi_image_free(p);
    // Where the picture itself is within the text's part, so that it is not taken for text.
    const Live& l = LIVE[n];
    if (l.x1 && !l.down) {
        i.art.assign(320 * 200, 0);
        for (int y = 0; y < i.h; y++) for (int x = 0; x < i.w; x++) {
            const uint8_t* q = &i.rgb[(size_t(y) * i.w + x) * 3];
            if (std::max({q[0], q[1], q[2]}) > 24) i.art[size_t(y * 200 / i.h) * 320 + size_t(x * 320 / i.w)] = 1;
        }
    }
    return true;
}

void Pictures::read(const uint32_t* screen, int pitch, double gain) {
    const Live& l = LIVE[shown];
    if (!l.x1 || gain < .15) return;
    std::vector<uint32_t> t(320 * 200, 0);
    const std::vector<uint8_t>& art = img[shown].art;
    for (int y = l.y0; y < l.y1; y++) for (int x = l.x0; x < l.x1; x++) {
        const uint32_t p = screen[(y + GAME_ROW) * pitch + x * 2] & 0xFFFFFF;
        if (!p || (!art.empty() && art[size_t(y) * 320 + size_t(x)])) continue;
        uint32_t o = 0;
        for (int c = 16; c >= 0; c -= 8) o = o << 8 | uint32_t(std::min(255., (p >> c & 255) / std::min(1., gain)));
        t[size_t(y) * 320 + size_t(x)] = o;
    }
    if (t != letters) { letters = std::move(t); textChanged = true; }
}

// The text: its pixels' brightness spread smoothly, and a clean outline drawn where it falls off.
bool Pictures::text(int w, int h, std::vector<uint32_t>& out, int& top, int& rows) {
    const Live& l = LIVE[std::max(shown, 0)];
    const float sx = float(w) / 320, sy = float(h) / 200;
    top = int(float(l.y0 + l.down) * sy); rows = std::min(h - top, int(float(l.y1 - l.y0) * sy));
    if (shown < 0 || !l.x1 || letters.empty() || w < 320 || h < 200) return false;
    textChanged = false;
    out.assign(size_t(w) * rows, 0);
    int most = 1;
    auto bright = [](uint32_t p) { return int(std::max({p >> 16 & 255, p >> 8 & 255, p & 255})); };
    for (uint32_t p : letters) most = std::max(most, bright(p));
    static const float SPREAD = .5f;                                    // in the original's pixels
    struct Tap { int from; float k[5]; };
    auto taps = [](int n, float scale, float first) {
        std::vector<Tap> t(static_cast<size_t>(n));
        for (int i = 0; i < n; i++) {
            const float c = first + (float(i) + .5f) / scale - .5f;
            Tap& q = t[size_t(i)];
            q.from = int(std::floor(c + .5f)) - 2;
            for (int j = 0; j < 5; j++) { const float d = float(q.from + j) - c; q.k[j] = std::exp(-d * d / (2 * SPREAD * SPREAD)) / (SPREAD * 2.5066f); }
        }
        return t;
    };
    const auto tx = taps(w, sx, 0), ty = taps(rows, sy, float(top) / sy - float(l.down));
    // weight, then colour times weight
    std::vector<float> mid(size_t(w) * 200 * 4, 0.f);
    std::vector<uint8_t> used(200, 0);
    for (int y = l.y0; y < l.y1; y++) {
        float line[320][4] = {};
        for (int x = l.x0; x < l.x1; x++) if (const uint32_t p = letters[size_t(y) * 320 + size_t(x)]) {
            const float v = std::min(1.f, float(bright(p)) / float(most) * 1.25f);
            line[x][0] = v; used[size_t(y)] = 1;
            for (int c = 0; c < 3; c++) line[x][c + 1] = v * v * float(p >> (16 - 8 * c) & 255) / float(bright(p));
        }
        if (used[size_t(y)]) for (int X = 0; X < w; X++) for (int j = 0; j < 5; j++) {
            const int x = tx[size_t(X)].from + j;
            if (x >= 0 && x < 320 && line[x][0] > 0) for (int c = 0; c < 4; c++) mid[(size_t(y) * w + size_t(X)) * 4 + size_t(c)] += line[x][c] * tx[size_t(X)].k[j];
        }
    }
    const float level = std::min(235.f, float(most) * 1.25f);           // a little brighter, to be read easily
    for (int Y = 0; Y < rows; Y++) for (int X = 0; X < w; X++) {
        float s[4] = {};
        for (int j = 0; j < 5; j++) {
            const int y = ty[size_t(Y)].from + j;
            if (y < 0 || y > 199 || !used[size_t(y)]) continue;
            const float* q = &mid[(size_t(y) * w + size_t(X)) * 4];
            for (int c = 0; c < 4; c++) s[c] += q[c] * ty[size_t(Y)].k[j];
        }
        const float a = std::clamp((s[0] - .36f) * sy * .75f + .5f, 0.f, 1.f);
        if (a <= 0) continue;
        const float peak = std::max({s[1], s[2], s[3], .001f}), shade = std::clamp(.62f + s[0] * .45f, 0.f, 1.f);
        uint32_t v = uint32_t(a * 255 + .5f);
        for (int c = 1; c < 4; c++) v = v << 8 | uint32_t(s[c] / peak * shade * level);
        out[size_t(Y) * w + size_t(X)] = v;
    }
    return true;
}

typedef uint32_t Sums[H + 1][W + 1][3];
struct Match { double likeness = 0, gain = 0; bool whole = false; };    // likeness 1: the same but for brightness

static bool ignored(int n, int x, int y) {                              // cells that hold text
    const Live& l = LIVE[n];
    return l.x1 && x * 16 + 16 > l.x0 + 4 && x * 16 < l.x1 && y * 16 + 16 > l.y0 + GAME_ROW && y * 16 < l.y1 + GAME_ROW - 10;
}

static Match compare(const Sums& sum, int n) {
    static float wants[Pictures::COUNT][CH][CW][3];
    static bool ready = false;
    if (!ready) {
        for (int k = 0; k < Pictures::COUNT; k++) for (int i = 0; i < CW * CH * 3; i++) {
            const char s[3] = {LOOKS[k][i * 2], LOOKS[k][i * 2 + 1], 0};
            wants[k][i / 3 / CW][i / 3 % CW][i % 3] = float(strtol(s, nullptr, 16));
        }
        ready = true;
    }
    const auto& want = wants[n];
    Match m;
    for (int oy = -6; oy <= 6; oy += 2) for (int ox = -4; ox <= 4; ox += 2) {
        double a = 0, b = 0, bb = 0, aa[3] = {}, ab[3] = {};             // products apart for the top, middle and bottom
        for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) {
            const int x0 = std::clamp(x * 16 + ox, 0, W), x1 = std::clamp(x * 16 + 16 + ox, 0, W), y0 = std::clamp(y * 16 + oy, 0, H), y1 = std::clamp(y * 16 + 16 + oy, 0, H);
            const int band = y < 3 ? 0 : y < 11 ? 1 : 2;
            for (int c = 0; c < 3; c++) {
                const double p = want[y][x][c], q = ignored(n, x, y) ? 0 : double(sum[y1][x1][c] - sum[y0][x1][c] - sum[y1][x0][c] + sum[y0][x0][c]) / 512;
                a += p; b += q; bb += q * q; ab[band] += p * q; aa[band] += p * p;
            }
        }
        const double N = CW * CH * 3, pp = aa[0] + aa[1] + aa[2], pq = ab[0] + ab[1] + ab[2], va = pp - a * a / N, vb = bb - b * b / N;
        const double r = vb > 0 ? (pq - a * b / N) / std::sqrt(va * vb) : 0;
        if (r <= m.likeness) continue;
        m.likeness = r;
        m.gain = pq / pp;
        m.whole = true;                                                 // all parts there, equally bright
        for (int i = 0; i < 3; i++) if (ab[i] < aa[i] * m.gain * .6 || ab[i] > aa[i] * m.gain * 1.6) m.whole = false;
    }
    return m;
}

void Pictures::update(const uint32_t* screen, int pitch, bool playing) {
    static Sums sum;
    int top = 0;
    for (int y = 0; y < H; y++) {
        uint32_t row[3] = {0, 0, 0};
        for (int x = 0; x < W; x++) for (int c = 0; c < 3; c++) {
            const int s = 16 - c * 8, v = screen[y * pitch + x * 2] >> s & 255, v2 = screen[y * pitch + x * 2 + 1] >> s & 255;
            row[c] += uint32_t(v + v2);
            top = std::max({top, v, v2});
            sum[y + 1][x + 1][c] = sum[y][x + 1][c] + row[c];
        }
    }
    int best = -1;
    bool nearly = false;
    Match m;
    if (top) for (int i = 0; i < COUNT; i++) {
        if (img[i].rgb.empty()) continue;
        const Match t = compare(sum, i);
        if (t.whole && t.likeness > (i == shown ? .78 : .87) && t.likeness > m.likeness) { best = i; m = t; }
        if (t.likeness > (intro || i == shown ? .55 : .72) && !playing) nearly = true;
    }

    if (passing != NONE) {                                              // the player wants the next one
        if (playing) { reset(); intro = false; }
        else if (best >= 0 && best != passing) { passing = NONE; dawn = 50; }
        else {
            there = !gone && top && (best == passing || passing == UNKNOWN);
            if (!there) gone = true;
            if (!top) strange = 0;
            else if (gone && ++strange >= 125 && best < 0) passing = NONE;
            return;
        }
    }

    if (best >= 0 && (shown < 0 || shown == best)) {
        // Follow the original's brightness, gliding over the 16 steps of its fades.
        if (shown != best) { letters.clear(); textChanged = true; }
        shown = best; intro = true;
        read(screen, pitch, m.gain);
        const float to = m.gain > .97 ? 1.f : float(m.gain);
        light += std::clamp(to - light, -.10f, .06f);
        veil = 0; held = strange = 0; dawn = 50;
        return;
    }
    if (shown >= 0) {
        if (top > 0x44 && best < 0 && nearly && held < 100) { held++; return; }     // disturbed: wait
        light -= top && top <= 0x44 ? .02f : .10f;                      // it is over: to black first
        if (light > 0) return;
        shown = -1; light = veil = 0; held = strange = 0; dawn = 50;
        return;
    }
    if (playing) intro = false;
    if (top == 0 && intro) { dawn = 50; held = strange = 0; veil = 0; return; }
    if (intro || nearly) {
        if (intro && top <= 0x44 && dawn > 0) { dawn--; return; }       // a fade-in, too dark to tell yet
        if (nearly && held < 150) { held++; veil = 0; return; }         // a picture being put together
        // Something unknown: black, unless it stays, for then it may be there to be read.
        if (intro && strange < 125) { strange++; veil = 0; return; }
    } else {
        held = 0;
        // Between two parts of the game, too, a picture shows only when it is known, or stays.
        if (playing) strange = 0;
        else if (!top) { strange = 0; veil = 0; return; }
        else if (strange < 125) { strange++; veil = 0; return; }
    }
    dawn = 0;
    veil = std::min(1.f, veil + .10f);
}

void Pictures::skip() {
    const int old = shown;
    reset();
    passing = old >= 0 ? old : int(UNKNOWN);
    there = true; gone = false;
}

std::vector<uint32_t> Pictures::scaled(int n, int h, int& w) const {
    const Image& im = img[n];
    if (im.rgb.empty() || h < 1) { w = 0; return {}; }
    w = std::max(1, int(std::lround(double(h) * im.w / im.h)));
    std::vector<uint32_t> out(size_t(w) * h);
    struct Tap { int from; std::vector<float> k; };
    auto taps = [](int in, int n) {                                     // triangle filter, at least one pixel wide
        std::vector<Tap> t(n);
        const double s = double(in) / n, r = std::max(1.0, s);
        for (int i = 0; i < n; i++) {
            const double c = (i + .5) * s - .5;
            const int a = std::max(0, int(std::ceil(c - r))), b = std::min(in - 1, int(std::floor(c + r)));
            double total = 0;
            t[i].from = a;
            for (int j = a; j <= b; j++) { double v = std::max(0.0, 1 - std::abs(j - c) / r); t[i].k.push_back(float(v)); total += v; }
            for (float& v : t[i].k) v = float(v / total);
        }
        return t;
    };
    const auto tx = taps(im.w, w), ty = taps(im.h, h);
    std::vector<float> mid(size_t(w) * im.h * 3);
    for (int y = 0; y < im.h; y++) for (int x = 0; x < w; x++) for (int c = 0; c < 3; c++) {
        float v = 0;
        const uint8_t* p = &im.rgb[(size_t(y) * im.w + tx[x].from) * 3 + c];
        for (float k : tx[x].k) { v += k * *p; p += 3; }
        mid[(size_t(y) * w + x) * 3 + c] = v;
    }
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        uint32_t o = 0xFF;
        for (int c = 0; c < 3; c++) {
            float v = 0;
            for (size_t j = 0; j < ty[y].k.size(); j++) v += ty[y].k[j] * mid[((ty[y].from + j) * w + x) * 3 + c];
            o = o << 8 | uint32_t(std::clamp(v + .5f, 0.f, 255.f));
        }
        out[size_t(y) * w + x] = o;
    }
    return out;
}
