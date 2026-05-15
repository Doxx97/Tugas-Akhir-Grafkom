#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm/glm.hpp>
#include <glm/glm/gtc/matrix_transform.hpp>
#include <glm/glm/gtc/type_ptr.hpp>

#include <shader_m.h>
#include <camera.h>
#include <model.h>

#include <imgui.h>
#include <imgui/backends/imgui_impl_glfw.h>
#include <imgui/backends/imgui_impl_opengl3.h>

#include <vector>
#include <cmath>
#include <string>
#include <map>
#include <iostream>

// =========================================================
// FORWARD DECLARATIONS
// =========================================================
void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void mouse_callback(GLFWwindow* window, double xpos, double ypos);
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
void processInput(GLFWwindow* window);

// =========================================================
// CONSTANTS
// =========================================================
const unsigned int SCR_WIDTH  = 1920;
const unsigned int SCR_HEIGHT = 1080;

// Posisi Matahari — TEPAT di titik origin dunia (0,0,0)
// Semua orbit ring HARUS berpusat di sini.
// Planet bergerak dengan cos/sin relatif terhadap titik ini.
const glm::vec3 SUN_POSITION = glm::vec3(0.0f, 0.0f, 0.0f);

// ---------------------------------------------------------------------------
// Kecepatan orbit (relatif, Earth = 1.0)
// Rumus: T_relatif = 365.25 / T_planet_hari
//   Mercury  = 365.25 /  87.97  = 4.152
//   Venus    = 365.25 / 224.70  = 1.626
//   Earth    = 365.25 / 365.25  = 1.000
//   Mars     = 365.25 / 686.97  = 0.532
//   Jupiter  = 365.25 / 4332.59 = 0.0843
//   Saturn   = 365.25 / 10759.2 = 0.0340
//   Uranus   = 365.25 / 30688.5 = 0.0119
//   Neptune  = 365.25 / 60182.0 = 0.00607
// ---------------------------------------------------------------------------
namespace OrbitSpeed {
    constexpr float MERCURY = 4.152f;
    constexpr float VENUS   = 1.626f;
    constexpr float EARTH   = 1.000f;
    constexpr float MARS    = 0.532f;
    constexpr float JUPITER = 0.0843f;
    constexpr float SATURN  = 0.0340f;
    constexpr float URANUS  = 0.0119f;
    constexpr float NEPTUNE = 0.00607f;
}

// ---------------------------------------------------------------------------
// Kecepatan rotasi aksial (relatif, Earth = 1.0)
// Rumus: R_relatif = 24.0 / T_rotasi_jam
//   Mercury  = 24 / 1407.6  =  0.01706  (sangat lambat)
//   Venus    = 24 / 5832.5  = -0.00411  (retrograde)
//   Earth    = 24 / 24.0    =  1.000
//   Mars     = 24 / 24.62   =  0.9748
//   Jupiter  = 24 / 9.925   =  2.4182
//   Saturn   = 24 / 10.656  =  2.2523
//   Uranus   = 24 / 17.24   = -1.3916   (retrograde)
//   Neptune  = 24 / 16.11   =  1.4898
// ---------------------------------------------------------------------------
namespace RotationSpeed {
    constexpr float MERCURY =  0.017f;
    constexpr float VENUS   = -0.004f;
    constexpr float EARTH   =  1.000f;
    constexpr float MARS    =  0.975f;
    constexpr float JUPITER =  2.418f;
    constexpr float SATURN  =  2.252f;
    constexpr float URANUS  = -1.392f;
    constexpr float NEPTUNE =  1.490f;
}

// Faktor skala rotasi visual agar tidak terlalu cepat di layar
// Earth berputar ~1x per 6 detik real saat timeScale=1.0
constexpr float BASE_ROTATION_SPEED = 0.15f;

// =========================================================
// GLOBAL STATE
// =========================================================
Camera camera(glm::vec3(0.0f, 5.0f, 22.0f));

float lastX      = SCR_WIDTH  / 2.0f;
float lastY      = SCR_HEIGHT / 2.0f;
bool  firstMouse = true;

float deltaTime = 0.0f;
float lastFrame = 0.0f;

bool mousePressed     = false;
bool simulationPaused = false;
bool pKeyPressed      = false;

float timeScale = 0.5f;

std::string selectedPlanet = "";
std::string hoveredPlanet  = "";
glm::vec3   selectedPlanetPosition;

// Offset koreksi geometric center model Matahari
// Dihitung saat runtime dari file .obj
glm::vec3 sunModelOffset(0.0f);

// =========================================================
// STRUCTS
// =========================================================
struct Planet {
    Model*      model;
    std::string name;
    float       orbitRadius;
    float       orbitSpeed;      // kecepatan orbit (relatif Earth=1)
    float       rotationSpeed;   // kecepatan rotasi aksial (relatif Earth=1)
    float       scale;
    float       axialTiltDeg;    // kemiringan sumbu asli (derajat) — untuk info UI
    glm::vec3   currentPosition;
};

// =========================================================
// CROSSHAIR
// =========================================================
float crosshairVertices[] = {
     0.0f,  0.02f,
     0.02f, 0.0f,
     0.0f, -0.02f,
    -0.02f, 0.0f
};

// =========================================================
// CUBEMAP LOADER
// =========================================================
unsigned int loadCubemap(const std::vector<std::string>& faces)
{
    unsigned int textureID;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_CUBE_MAP, textureID);

    int width, height, nrChannels;
    for (unsigned int i = 0; i < faces.size(); i++)
    {
        unsigned char* data = stbi_load(
            faces[i].c_str(), &width, &height, &nrChannels, 0
        );
        if (data)
        {
            glTexImage2D(
                GL_TEXTURE_CUBE_MAP_POSITIVE_X + i,
                0, GL_RGB, width, height, 0,
                GL_RGB, GL_UNSIGNED_BYTE, data
            );
            stbi_image_free(data);
        }
        else
        {
            std::cerr << "[ERROR] Cubemap gagal load: " << faces[i] << std::endl;
            stbi_image_free(data);
        }
    }

    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    return textureID;
}

// =========================================================
// ORBIT GEOMETRY — flat di bidang XZ, berpusat di SUN_POSITION
// Karena SUN_POSITION = (0,0,0), ring vertices langsung di world origin.
// Model matrix saat render = identity (tidak ada translate/scale).
// =========================================================
std::vector<float> createOrbit(float radius, int segments = 128)
{
    std::vector<float> vertices;
    vertices.reserve(segments * 3);
    for (int i = 0; i < segments; i++)
    {
        float angle = 2.0f * glm::pi<float>() * i / segments;
        // Berpusat di origin (SUN_POSITION = 0,0,0)
        vertices.push_back(SUN_POSITION.x + std::cos(angle) * radius);
        vertices.push_back(SUN_POSITION.y + 0.0f);
        vertices.push_back(SUN_POSITION.z + std::sin(angle) * radius);
    }
    return vertices;
}

// =========================================================
// Hitung posisi orbit — berpusat TEPAT di SUN_POSITION, Y selalu 0
// =========================================================
glm::vec3 computeOrbitPosition(float simTime, float orbitSpeed, float orbitRadius)
{
    float angle = simTime * orbitSpeed;
    // Orbit berpusat di SUN_POSITION (0,0,0)
    // cos/sin menghasilkan lingkaran sempurna di bidang XZ
    return SUN_POSITION + glm::vec3(
        std::cos(angle) * orbitRadius,
        0.0f,
        std::sin(angle) * orbitRadius
    );
}

// =========================================================
// Jarak layar (pixel) dari titik tengah crosshair ke planet
// =========================================================
float getPlanetScreenDistance(
    double           mouseX,
    double           mouseY,
    const glm::vec3& worldPos,
    const glm::mat4& projection,
    const glm::mat4& view)
{
    glm::vec4 viewport(0, 0, SCR_WIDTH, SCR_HEIGHT);
    glm::vec3 screenPos = glm::project(worldPos, view, projection, viewport);
    screenPos.y = SCR_HEIGHT - screenPos.y;

    float dx = static_cast<float>(mouseX) - screenPos.x;
    float dy = static_cast<float>(mouseY) - screenPos.y;
    return std::sqrt(dx * dx + dy * dy);
}

// =========================================================
// PLANET DESCRIPTIONS
// =========================================================
std::map<std::string, std::string> planetDescriptions = {
    {
        "Moon",
        "Bulan adalah satu-satunya satelit alami Bumi dan benda langit paling terang di langit malam. "
        "Dengan diameter sekitar 3.474 km (sekitar 27% diameter Bumi), Bulan adalah satelit terbesar "
        "kelima di Tata Surya. Jarak rata-rata Bulan dari Bumi adalah sekitar 384.400 km.\n\n"
        "Bulan mengorbit Bumi setiap ~27,3 hari dan berotasi pada porosnya dalam waktu yang sama "
        "(fenomena ini disebut rotasi sinkron atau tidal-locking), itulah mengapa kita selalu "
        "melihat sisi yang sama dari Bulan. Bulan tidak memiliki atmosfer, sehingga suhu "
        "permukaannya sangat ekstrem: 127 derajat Celsius siang hari dan -173 derajat Celsius malam hari.\n\n"
        "Bulan memiliki pengaruh besar terhadap Bumi: gravitasinya menciptakan pasang-surut laut "
        "dan menstabilkan kemiringan sumbu rotasi Bumi (23,5 derajat) yang menghasilkan empat musim. "
        "Bulan terbentuk sekitar 4,5 miliar tahun lalu, kemungkinan akibat tabrakan besar antara "
        "Bumi purba dengan benda seukuran Mars yang disebut Theia. Pada 1969, Apollo 11 membawa "
        "manusia pertama (Neil Armstrong dan Buzz Aldrin) ke permukaan Bulan."
    },
    {
        "Sun",
        "Matahari adalah bintang pusat Tata Surya kita dan sumber energi utama bagi seluruh kehidupan "
        "di Bumi. Matahari merupakan bola plasma raksasa yang terdiri dari sekitar 73% hidrogen dan 25% "
        "helium. Diameternya mencapai sekitar 1,39 juta kilometer (sekitar 109 kali diameter Bumi) "
        "dengan massa yang mencapai 99,86% dari total massa seluruh Tata Surya.\n\n"
        "Inti Matahari bersuhu sekitar 15 juta derajat Celsius, tempat reaksi fusi nuklir mengubah "
        "hidrogen menjadi helium dan melepaskan energi luar biasa. Energi ini membutuhkan waktu hingga "
        "100.000 tahun untuk naik dari inti ke permukaan, namun hanya 8 menit untuk menjangkau Bumi "
        "setelah dipancarkan sebagai cahaya.\n\n"
        "Permukaan Matahari (fotosfer) bersuhu sekitar 5.500 derajat Celsius dan memperlihatkan bintik "
        "matahari, lidah api (solar flare), dan ejeksi massa korona (CME) yang mempengaruhi cuaca luar "
        "angkasa. Matahari berumur sekitar 4,6 miliar tahun dan masih akan bersinar sekitar 5 miliar "
        "tahun lagi sebelum berevolusi menjadi bintang raksasa merah."
    },
    {
        "Mercury",
        "Merkurius adalah planet terdekat dengan Matahari sekaligus planet terkecil di Tata Surya, "
        "berdiameter hanya sekitar 4.879 km. Planet ini menyelesaikan satu orbit hanya dalam 88 hari "
        "Bumi, namun berotasi sangat lambat (satu hari Merkurius setara 59 hari Bumi).\n\n"
        "Perbedaan suhu siang-malam Merkurius sangat ekstrem: 430 derajat Celsius di siang hari dan "
        "-180 derajat Celsius di malam hari, karena hampir tidak memiliki atmosfer. Permukaannya "
        "dipenuhi kawah meteorit; kawah terbesar, Caloris Basin, berdiameter sekitar 1.550 km.\n\n"
        "Merkurius tidak memiliki satelit alami maupun cincin, namun memiliki inti besi yang sangat "
        "besar relatif terhadap ukurannya, menghasilkan medan magnet lemah sekitar 1% dari Bumi."
    },
    {
        "Venus",
        "Venus adalah planet kedua dari Matahari dan sering disebut kembaran Bumi karena ukurannya "
        "yang hampir sama (diameter sekitar 12.104 km). Atmosfernya tebal didominasi CO2 (96,5%), "
        "menciptakan efek rumah kaca dahsyat sehingga suhu permukaannya rata-rata 465 derajat Celsius.\n\n"
        "Tekanan atmosfer di permukaan Venus 92 kali tekanan Bumi, setara kedalaman 900 m di lautan. "
        "Venus berotasi sangat lambat dan retrograde (berlawanan arah): satu hari Venus (243 hari Bumi) "
        "lebih panjang dari satu tahunnya (225 hari Bumi).\n\n"
        "Venus sangat terang dilihat dari Bumi karena awan tebalnya memantulkan cahaya Matahari, "
        "sehingga dijuluki Bintang Kejora yang terlihat bahkan saat siang hari."
    },
    {
        "Earth",
        "Bumi adalah planet ketiga dari Matahari dan satu-satunya tempat yang diketahui mendukung "
        "kehidupan. Diameter Bumi sekitar 12.742 km dengan jarak dari Matahari yang tepat, air cair "
        "di permukaan, dan atmosfer yang kaya nitrogen dan oksigen.\n\n"
        "Sekitar 71% permukaan Bumi tertutup air, itulah mengapa Bumi tampak biru dari luar angkasa "
        "dan dijuluki Pale Blue Dot. Lapisan ozon melindungi dari radiasi ultraviolet, sementara "
        "medan magnet melindungi dari partikel angin Matahari.\n\n"
        "Bumi memiliki satu satelit alami (Bulan) yang berperan menstabilkan kemiringan sumbu dan "
        "menciptakan pasang-surut laut. Kemiringan sumbu 23,5 derajat menciptakan empat musim "
        "sepanjang tahun. Bumi berumur sekitar 4,5 miliar tahun."
    },
    {
        "Mars",
        "Mars adalah planet keempat dari Matahari, dikenal sebagai Planet Merah karena oksida besi "
        "di permukaannya. Diameternya sekitar 6.779 km dan membutuhkan 687 hari Bumi untuk satu orbit.\n\n"
        "Mars adalah rumah bagi fitur geologi paling menakjubkan: Olympus Mons (gunung berapi "
        "tertinggi Tata Surya, 21,9 km atau hampir 3x Everest) dan Valles Marineris (ngarai sepanjang "
        "4.000 km). Atmosfer Mars sangat tipis (1% dari Bumi), suhu rata-rata -60 derajat Celsius.\n\n"
        "Mars memiliki dua bulan kecil yaitu Phobos dan Deimos. Banyak misi luar angkasa telah dan "
        "sedang menjelajahi Mars dengan tujuan jangka panjang misi berawak manusia."
    },
    {
        "Jupiter",
        "Jupiter adalah planet terbesar di Tata Surya dengan diameter sekitar 139.820 km atau lebih "
        "dari 11 kali diameter Bumi. Massa Jupiter begitu besar sehingga semua planet lain jika "
        "digabung hanya sekitar 40% massa Jupiter. Jupiter adalah raksasa gas (hidrogen dan helium).\n\n"
        "Ciri paling terkenal Jupiter adalah Bintik Merah Besar, yaitu badai raksasa yang berlangsung "
        "setidaknya 350 tahun dan berukuran lebih besar dari Bumi. Jupiter berotasi paling cepat di "
        "Tata Surya dengan satu hari hanya sekitar 9,9 jam Bumi.\n\n"
        "Jupiter memiliki setidaknya 95 bulan, termasuk empat Galileo: Io (paling vulkanik aktif), "
        "Europa (lautan bawah es, kandidat kehidupan), Ganymede (bulan terbesar Tata Surya), "
        "dan Callisto. Jupiter butuh sekitar 12 tahun untuk satu orbit."
    },
    {
        "Saturn",
        "Saturnus adalah planet keenam dari Matahari, terkenal dengan sistem cincinnya yang megah. "
        "Cincin Saturnus terdiri dari miliaran partikel es dan batu yang membentang 280.000 km namun "
        "hanya setebal sekitar 20 meter di beberapa bagian. Diameternya sekitar 116.460 km.\n\n"
        "Keunikan Saturnus: kepadatan rata-ratanya lebih rendah dari air sehingga secara teori akan "
        "mengapung di lautan raksasa! Planet ini butuh sekitar 29,4 tahun Bumi untuk satu orbit.\n\n"
        "Saturnus memiliki setidaknya 146 bulan, terbanyak di Tata Surya. Titan memiliki atmosfer "
        "tebal dan danau metana cair. Enceladus menyemburkan geyser uap air yang menunjukkan lautan "
        "bawah permukaan sebagai kandidat potensial untuk kehidupan."
    },
    {
        "Uranus",
        "Uranus adalah planet ketujuh dari Matahari, raksasa es berdiameter sekitar 50.724 km. Warna "
        "biru kehijauannya berasal dari metana di atmosfer yang menyerap cahaya merah. "
        "Butuh sekitar 84 tahun untuk satu orbit.\n\n"
        "Keunikan Uranus: sumbu rotasinya miring sekitar 98 derajat dari bidang orbit sehingga planet "
        "ini berputar miring ke samping seperti berguling! Akibatnya setiap kutub mengalami siang atau "
        "malam selama sekitar 42 tahun. Seperti Venus, Uranus berotasi retrograde.\n\n"
        "Suhu puncak awan Uranus bisa turun hingga -224 derajat Celsius menjadikannya planet dengan "
        "atmosfer terdingin di Tata Surya. Uranus memiliki 13 cincin dan 28 bulan, semua dinamai dari "
        "karakter karya Shakespeare dan Alexander Pope."
    },
    {
        "Neptune",
        "Neptunus adalah planet kedelapan dan terjauh dari Matahari, berdiameter sekitar 49.244 km. "
        "Warna birunya lebih dalam dari Uranus karena kandungan metana dan faktor lain. Neptunus butuh "
        "sekitar 165 tahun Bumi untuk satu orbit. Sejak ditemukan tahun 1846, baru satu orbit penuh!\n\n"
        "Neptunus adalah planet paling berangin di Tata Surya dengan angin mencapai 2.100 km/jam, "
        "lebih cepat dari kecepatan suara di Bumi. Badai Great Dark Spot pernah terdeteksi oleh "
        "Voyager 2 pada 1989 namun kemudian menghilang.\n\n"
        "Neptunus memiliki 16 bulan; Triton (terbesar) mengorbit retrograde dan kemungkinan merupakan "
        "objek yang tertangkap dari Sabuk Kuiper. Permukaan Triton bersuhu -235 derajat Celsius dengan "
        "geyser nitrogen aktif. Neptunus juga memiliki 5 cincin tipis."
    }
};

// =========================================================
// MAIN
// =========================================================
int main()
{
    if (!glfwInit())
    {
        std::cerr << "[ERROR] Gagal inisialisasi GLFW" << std::endl;
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(
        SCR_WIDTH, SCR_HEIGHT, "Solar System", NULL, NULL
    );
    if (!window)
    {
        std::cerr << "[ERROR] Gagal membuat GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }

    {
        GLFWimage images[1];
        images[0].pixels = stbi_load(
            "icon.png", &images[0].width, &images[0].height, 0, 4
        );
        if (images[0].pixels)
        {
            glfwSetWindowIcon(window, 1, images);
            stbi_image_free(images[0].pixels);
        }
    }

    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cerr << "[ERROR] Gagal inisialisasi GLAD" << std::endl;
        return -1;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.FontGlobalScale = 1.2f;
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    stbi_set_flip_vertically_on_load(true);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_STENCIL_TEST);
    glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);

    Shader ourShader      ("src/planet.vs",    "src/planet.fs");
    Shader skyboxShader   ("src/skybox.vs",    "src/skybox.fs");
    Shader crosshairShader("src/crosshair.vs", "src/crosshair.fs");
    Shader outlineShader  ("src/outline.vs",   "src/outline.fs");

    float skyboxVertices[] = {
        -1.0f,  1.0f, -1.0f,  -1.0f, -1.0f, -1.0f,   1.0f, -1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,   1.0f,  1.0f, -1.0f,  -1.0f,  1.0f, -1.0f,
        -1.0f, -1.0f,  1.0f,  -1.0f, -1.0f, -1.0f,  -1.0f,  1.0f, -1.0f,
        -1.0f,  1.0f, -1.0f,  -1.0f,  1.0f,  1.0f,  -1.0f, -1.0f,  1.0f,
         1.0f, -1.0f, -1.0f,   1.0f, -1.0f,  1.0f,   1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,   1.0f,  1.0f, -1.0f,   1.0f, -1.0f, -1.0f,
        -1.0f, -1.0f,  1.0f,  -1.0f,  1.0f,  1.0f,   1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,   1.0f, -1.0f,  1.0f,  -1.0f, -1.0f,  1.0f,
        -1.0f,  1.0f, -1.0f,   1.0f,  1.0f, -1.0f,   1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,  -1.0f,  1.0f,  1.0f,  -1.0f,  1.0f, -1.0f,
        -1.0f, -1.0f, -1.0f,  -1.0f, -1.0f,  1.0f,   1.0f, -1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,  -1.0f, -1.0f,  1.0f,   1.0f, -1.0f,  1.0f
    };

    unsigned int skyboxVAO, skyboxVBO;
    glGenVertexArrays(1, &skyboxVAO);
    glGenBuffers(1, &skyboxVBO);
    glBindVertexArray(skyboxVAO);
    glBindBuffer(GL_ARRAY_BUFFER, skyboxVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(skyboxVertices), skyboxVertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    unsigned int crosshairVAO, crosshairVBO;
    glGenVertexArrays(1, &crosshairVAO);
    glGenBuffers(1, &crosshairVBO);
    glBindVertexArray(crosshairVAO);
    glBindBuffer(GL_ARRAY_BUFFER, crosshairVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(crosshairVertices), crosshairVertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    stbi_set_flip_vertically_on_load(false);
    std::vector<std::string> faces = {
        "src/skybox/bkg1_right.png",
        "src/skybox/bkg1_left.png",
        "src/skybox/bkg1_top.png",
        "src/skybox/bkg1_bot.png",
        "src/skybox/bkg1_front.png",
        "src/skybox/bkg1_back.png"
    };
    unsigned int cubemapTexture = loadCubemap(faces);

    Model sunModel    ("src/objects/planet/sun/sun.obj");
    Model mercuryModel("src/objects/planet/mercury/mercury.obj");

    // Geometric center sun.obj sudah diketahui: (1.0, 0.830623, 0.924371)
    // Offset = negatif center → digunakan untuk koreksi dalam object space
    // agar pusat visual Matahari tepat di SUN_POSITION (0,0,0)
    sunModelOffset = glm::vec3(-1.0f, -0.830623f, -0.924371f);
    Model venusModel  ("src/objects/planet/venus/venus.obj");
    Model earthModel  ("src/objects/planet/earth/earth.obj");
    Model moonModel   ("src/objects/planet/moon/moon.obj");
    Model marsModel   ("src/objects/planet/mars/mars.obj");
    Model jupiterModel("src/objects/planet/jupiter/Jupiter.obj");
    Model saturnModel ("src/objects/planet/saturn/Saturn.obj");
    Model uranusModel ("src/objects/planet/uranus/uranus.obj");
    Model neptuneModel("src/objects/planet/neptune/neptune.obj");

    // Planet list — axialTiltDeg hanya untuk info UI, BUKAN untuk sumbu orbit
    std::vector<Planet> planets = {
        { &mercuryModel, "Mercury",  3.0f, OrbitSpeed::MERCURY, RotationSpeed::MERCURY, 0.15f,  0.034f },
        { &venusModel,   "Venus",    5.0f, OrbitSpeed::VENUS,   RotationSpeed::VENUS,   0.25f, 177.4f  },
        { &earthModel,   "Earth",    7.0f, OrbitSpeed::EARTH,   RotationSpeed::EARTH,   0.30f,  23.44f },
        { &marsModel,    "Mars",     9.0f, OrbitSpeed::MARS,    RotationSpeed::MARS,    0.22f,  25.19f },
        { &jupiterModel, "Jupiter", 13.0f, OrbitSpeed::JUPITER, RotationSpeed::JUPITER, 2.00f,   3.13f },
        { &saturnModel,  "Saturn",  17.0f, OrbitSpeed::SATURN,  RotationSpeed::SATURN,  1.20f,  26.73f },
        { &uranusModel,  "Uranus",  21.0f, OrbitSpeed::URANUS,  RotationSpeed::URANUS,  0.45f,  97.77f },
        { &neptuneModel, "Neptune", 25.0f, OrbitSpeed::NEPTUNE, RotationSpeed::NEPTUNE, 0.45f,  28.32f }
    };

    std::vector<unsigned int> orbitVAOs;
    std::vector<unsigned int> orbitVBOs;

    for (const Planet& planet : planets)
    {
        std::vector<float> orbitVerts = createOrbit(planet.orbitRadius);
        unsigned int VAO, VBO;
        glGenVertexArrays(1, &VAO);
        glGenBuffers(1, &VBO);
        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER,
            orbitVerts.size() * sizeof(float),
            orbitVerts.data(), GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        orbitVAOs.push_back(VAO);
        orbitVBOs.push_back(VBO);
    }

    // =========================================================
    // RENDER LOOP
    // =========================================================
    float pausedTime = 0.0f;

    while (!glfwWindowShouldClose(window))
    {
        float currentFrame = static_cast<float>(glfwGetTime());
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        processInput(window);

        glClearColor(0.02f, 0.02f, 0.05f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

        glm::mat4 projection = glm::perspective(
            glm::radians(camera.Zoom),
            (float)SCR_WIDTH / (float)SCR_HEIGHT,
            0.1f, 200.0f
        );
        glm::mat4 view = camera.GetViewMatrix();

        // Toggle pause
        if (glfwGetKey(window, GLFW_KEY_P) == GLFW_PRESS)
        {
            if (!pKeyPressed)
            {
                pKeyPressed      = true;
                simulationPaused = !simulationPaused;
                if (!simulationPaused) selectedPlanet = "";
            }
        }
        else { pKeyPressed = false; }

        // Waktu simulasi — terakumulasi saat berjalan, beku saat pause
        float simTime;
        if (simulationPaused)
        {
            simTime = pausedTime;
        }
        else
        {
            simTime    = currentFrame * timeScale;
            pausedTime = simTime;
        }

        // =========================================================
        // UPDATE POSISI PLANET — satu kali per frame, Y selalu 0
        // =========================================================
        for (Planet& planet : planets)
        {
            planet.currentPosition =
                computeOrbitPosition(simTime, planet.orbitSpeed, planet.orbitRadius);
            // Paksa Y=0 agar tidak ada planet yang naik/turun
            planet.currentPosition.y = 0.0f;
        }

        // =========================================================
        // DETEKSI HOVER & KLIK (dari crosshair tengah layar)
        // =========================================================
        hoveredPlanet = "";

        double centerX = SCR_WIDTH  / 2.0;
        double centerY = SCR_HEIGHT / 2.0;

        float   closestDist   = 999999.0f;
        Planet* closestPlanet = nullptr;

        for (Planet& planet : planets)
        {
            float dist = getPlanetScreenDistance(
                centerX, centerY,
                planet.currentPosition, projection, view
            );
            float clickRadius = std::max(planet.scale * 180.0f, 30.0f);

            if (dist < clickRadius && dist < closestDist)
            {
                closestDist   = dist;
                closestPlanet = &planet;
            }
        }

        if (closestPlanet)
        {
            hoveredPlanet = closestPlanet->name;
            if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS
                && !mousePressed)
            {
                mousePressed           = true;
                selectedPlanet         = closestPlanet->name;
                selectedPlanetPosition = closestPlanet->currentPosition;
                simulationPaused       = true;
                std::cout << "[INFO] Dipilih: " << selectedPlanet << std::endl;
            }
        }

        // Cek hover Matahari
        {
            float sunDist = getPlanetScreenDistance(
                centerX, centerY, SUN_POSITION, projection, view
            );
            if (sunDist < 200.0f && sunDist < closestDist)
            {
                closestDist   = sunDist;
                hoveredPlanet = "Sun";

                if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS
                    && !mousePressed)
                {
                    mousePressed           = true;
                    selectedPlanet         = "Sun";
                    selectedPlanetPosition = SUN_POSITION;
                    simulationPaused       = true;
                    std::cout << "[INFO] Matahari dipilih" << std::endl;
                }
            }
        }

        if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_RELEASE)
            mousePressed = false;

        // =========================================================
        // RENDER SETUP
        // =========================================================
        // (shader setup dilakukan per-section di bawah)

        // ----- Orbit Rings -----
        // Model matrix = identity → ring berpusat TEPAT di (0,0,0) = SUN_POSITION.
        // Gunakan ourShader dengan isSun=false dan model=identity.
        // Planet orbit radius IDENTIK dengan ring radius yang dibuat createOrbit().
        ourShader.use();
        ourShader.setMat4("projection", projection);
        ourShader.setMat4("view",       view);
        ourShader.setVec3("lightPos",   SUN_POSITION);
        ourShader.setVec3("viewPos",    camera.Position);
        ourShader.setVec3("lightColor", glm::vec3(1.0f));
        ourShader.setBool("isSun",      false);
        ourShader.setMat4("model",      glm::mat4(1.0f)); // identity = ring di origin

        for (int i = 0; i < (int)orbitVAOs.size(); i++)
        {
            glBindVertexArray(orbitVAOs[i]);
            glDrawArrays(GL_LINE_LOOP, 0, 128);
        }

        // =========================================================
        // RENDER MATAHARI — TIDAK berotasi (diam di pusat)
        // FIX #1: Hapus glm::rotate dari Matahari
        // =========================================================
        {
            glm::mat4 sunMat = glm::mat4(1.0f);
            // 1. Pindah ke posisi dunia (SUN_POSITION = 0,0,0)
            sunMat = glm::translate(sunMat, SUN_POSITION);
            // 2. Scale
            sunMat = glm::scale(sunMat, glm::vec3(1.5f));
            // 3. Koreksi offset geometric center model dalam object space
            //    → menggeser model agar pusat geometrinya tepat di origin lokal
            sunMat = glm::translate(sunMat, sunModelOffset);

            ourShader.setMat4("model", sunMat);
            ourShader.setBool("isSun", true);

            if (hoveredPlanet == "Sun")
            {
                glStencilFunc(GL_ALWAYS, 1, 0xFF);
                glStencilMask(0xFF);
            }
            else
            {
                glStencilFunc(GL_ALWAYS, 0, 0xFF);
                glStencilMask(0xFF);
            }

            sunModel.Draw(ourShader);
            ourShader.setBool("isSun", false);

            // Outline Matahari saat dihover
            if (hoveredPlanet == "Sun")
            {
                glStencilFunc(GL_NOTEQUAL, 1, 0xFF);
                glStencilMask(0x00);
                glDisable(GL_DEPTH_TEST);

                outlineShader.use();
                glm::mat4 outlineMat = glm::scale(sunMat, glm::vec3(1.06f));
                outlineShader.setMat4("projection", projection);
                outlineShader.setMat4("view",       view);
                outlineShader.setMat4("model",      outlineMat);
                sunModel.Draw(outlineShader);

                glStencilMask(0xFF);
                glEnable(GL_DEPTH_TEST);

                ourShader.use();
                glStencilFunc(GL_ALWAYS, 0, 0xFF);
                glStencilMask(0xFF);
            }
        }

        // =========================================================
        // RENDER PLANET
        // FIX #2: Orbit selalu flat (Y=0), posisi TIDAK dihitung ulang
        // FIX #3: axialTilt di sumbu X LOKAL (bukan Z global)
        //         sehingga tidak mendorong planet ke atas/bawah
        // FIX #5: Uranus & Neptune — orbit tetap Y=0
        // =========================================================
        glm::vec3 earthPosition(0.0f);

        for (Planet& planet : planets)
        {
            // Gunakan posisi yang sudah dihitung (Y=0 dijamin)
            glm::vec3 pos = planet.currentPosition;

            glm::mat4 model = glm::mat4(1.0f);

            // Step 1: Pindahkan ke posisi orbit di XZ plane
            model = glm::translate(model, pos);

            // Step 2: Kemiringan sumbu aksial — gunakan sumbu X LOKAL
            // (rotate setelah translate, sehingga tilt hanya visual,
            //  tidak mempengaruhi posisi Y dalam ruang dunia)
            model = glm::rotate(
                model,
                glm::radians(planet.axialTiltDeg),
                glm::vec3(1.0f, 0.0f, 0.0f)
            );

            // Step 3: Rotasi spin aksial planet
            model = glm::rotate(
                model,
                simTime * planet.rotationSpeed * BASE_ROTATION_SPEED,
                glm::vec3(0.0f, 1.0f, 0.0f)
            );

            // Step 4: Scale
            model = glm::scale(model, glm::vec3(planet.scale));

            ourShader.use();
            ourShader.setMat4("model", model);

            if (hoveredPlanet == planet.name)
            {
                glStencilFunc(GL_ALWAYS, 1, 0xFF);
                glStencilMask(0xFF);
            }
            else
            {
                glStencilFunc(GL_ALWAYS, 0, 0xFF);
                glStencilMask(0xFF);
            }

            planet.model->Draw(ourShader);

            if (hoveredPlanet == planet.name)
            {
                glStencilFunc(GL_NOTEQUAL, 1, 0xFF);
                glStencilMask(0x00);
                glDisable(GL_DEPTH_TEST);

                outlineShader.use();
                glm::mat4 outlineModel = glm::scale(model, glm::vec3(1.08f));
                outlineShader.setMat4("projection", projection);
                outlineShader.setMat4("view",       view);
                outlineShader.setMat4("model",      outlineModel);
                planet.model->Draw(outlineShader);

                glStencilMask(0xFF);
                glEnable(GL_DEPTH_TEST);

                ourShader.use();
                glStencilFunc(GL_ALWAYS, 0, 0xFF);
                glStencilMask(0xFF);
            }

            if (planet.name == "Earth")
                earthPosition = pos;
        }

        // =========================================================
        // RENDER BULAN — orbit flat mengelilingi Bumi (Y selalu 0)
        // Periode Bulan ~27.32 hari → relatif Earth orbit = 13.37×
        // Tapi dikali BASE_ORBIT_SCALE agar visual tidak terlalu cepat
        // =========================================================
        {
            // Kecepatan orbit Bulan = 13.37 × Earth, tapi karena
            // Earth orbit speed = 1.0 dan simTime sudah discale,
            // kita pakai nilai yang proporsional dengan planet lain.
            // 13.37 terlalu cepat secara visual → turunkan ke ~3.0
            // (tetap jauh lebih cepat dari Earth, tapi masih terlihat wajar)
            const float MOON_ORBIT_RADIUS = 1.0f;
            const float MOON_ORBIT_SPEED  = 3.0f; // proporsional & wajar secara visual

            float moonAngle = simTime * MOON_ORBIT_SPEED;
            glm::vec3 moonPos(
                earthPosition.x + std::cos(moonAngle) * MOON_ORBIT_RADIUS,
                0.0f,
                earthPosition.z + std::sin(moonAngle) * MOON_ORBIT_RADIUS
            );

            glm::mat4 moonMat = glm::mat4(1.0f);
            moonMat = glm::translate(moonMat, moonPos);
            // Tidal-locked: rotasi = periode orbit
            moonMat = glm::rotate(moonMat, moonAngle, glm::vec3(0.0f, 1.0f, 0.0f));
            moonMat = glm::scale(moonMat, glm::vec3(0.1f));

            ourShader.use();

            // ----- Hover & klik Bulan (dari crosshair) -----
            float moonDist = getPlanetScreenDistance(
                centerX, centerY, moonPos, projection, view
            );

            bool moonHovered = (moonDist < 30.0f && moonDist < closestDist);

            if (moonHovered)
            {
                hoveredPlanet = "Moon";
                closestDist   = moonDist;

                if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS
                    && !mousePressed)
                {
                    mousePressed           = true;
                    selectedPlanet         = "Moon";
                    selectedPlanetPosition = moonPos;
                    simulationPaused       = true;
                    std::cout << "[INFO] Bulan dipilih" << std::endl;
                }
            }

            // ----- Stencil outline saat hover -----
            if (hoveredPlanet == "Moon")
            {
                glStencilFunc(GL_ALWAYS, 1, 0xFF);
                glStencilMask(0xFF);
            }
            else
            {
                glStencilFunc(GL_ALWAYS, 0, 0xFF);
                glStencilMask(0xFF);
            }

            ourShader.setMat4("model", moonMat);
            moonModel.Draw(ourShader);

            if (hoveredPlanet == "Moon")
            {
                glStencilFunc(GL_NOTEQUAL, 1, 0xFF);
                glStencilMask(0x00);
                glDisable(GL_DEPTH_TEST);

                outlineShader.use();
                glm::mat4 moonOutline = glm::scale(moonMat, glm::vec3(1.08f));
                outlineShader.setMat4("projection", projection);
                outlineShader.setMat4("view",       view);
                outlineShader.setMat4("model",      moonOutline);
                moonModel.Draw(outlineShader);

                glStencilMask(0xFF);
                glEnable(GL_DEPTH_TEST);

                ourShader.use();
                glStencilFunc(GL_ALWAYS, 0, 0xFF);
                glStencilMask(0xFF);
            }
        }

        // =========================================================
        // RENDER SKYBOX
        // =========================================================
        glDepthFunc(GL_LEQUAL);
        skyboxShader.use();
        glm::mat4 skyboxView = glm::mat4(glm::mat3(view));
        skyboxShader.setMat4("view",       skyboxView);
        skyboxShader.setMat4("projection", projection);
        glBindVertexArray(skyboxVAO);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_CUBE_MAP, cubemapTexture);
        glDisable(GL_CULL_FACE);
        glDrawArrays(GL_TRIANGLES, 0, 36);
        glEnable(GL_CULL_FACE);
        glDepthFunc(GL_LESS);

        // =========================================================
        // RENDER CROSSHAIR
        // =========================================================
        glDisable(GL_DEPTH_TEST);
        crosshairShader.use();
        glBindVertexArray(crosshairVAO);
        glDrawArrays(GL_LINE_LOOP, 0, 4);
        glEnable(GL_DEPTH_TEST);

        // =========================================================
        // WINDOW TITLE
        // =========================================================
        if (!selectedPlanet.empty())
        {
            glfwSetWindowTitle(window,
                ("Solar System | Dipilih: " + selectedPlanet +
                 " | [P] Lanjutkan | [ESC] Keluar").c_str());
        }
        else
        {
            glfwSetWindowTitle(window,
                simulationPaused
                    ? "Solar System | DIJEDA | [P] Lanjutkan"
                    : "Solar System | [P] Pause | [ESC] Keluar");
        }

        // =========================================================
        // IMGUI
        // =========================================================
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        // Panel informasi planet/matahari
        if (!selectedPlanet.empty())
        {
            ImGui::SetNextWindowPos (ImVec2(20, 20),  ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(440, 0),  ImGuiCond_Always);
            ImGui::SetNextWindowBgAlpha(0.90f);

            ImGui::Begin("Informasi", nullptr,
                ImGuiWindowFlags_NoResize   |
                ImGuiWindowFlags_NoMove     |
                ImGuiWindowFlags_NoCollapse
            );

            ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.2f, 1.0f),
                "%s", selectedPlanet.c_str());
            ImGui::Separator();
            ImGui::Spacing();
            ImGui::TextWrapped("%s",
                planetDescriptions[selectedPlanet].c_str());
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            if (ImGui::Button("Lanjutkan Simulasi", ImVec2(-1, 0)))
            {
                simulationPaused = false;
                selectedPlanet   = "";
            }

            ImGui::End();
        }

        // Panel kontrol simulasi
        ImGui::SetNextWindowPos (ImVec2(SCR_WIDTH - 270.0f, 20.0f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(250, 0), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(0.80f);

        ImGui::Begin("Kontrol", nullptr,
            ImGuiWindowFlags_NoResize   |
            ImGuiWindowFlags_NoMove     |
            ImGuiWindowFlags_NoCollapse
        );

        ImGui::Text("Kecepatan Simulasi");
        ImGui::SliderFloat("##ts", &timeScale, 0.01f, 5.0f, "%.2fx");
        ImGui::Spacing();

        ImGui::TextColored(
            simulationPaused
                ? ImVec4(1.0f, 0.4f, 0.4f, 1.0f)
                : ImVec4(0.4f, 1.0f, 0.4f, 1.0f),
            "Status: %s",
            simulationPaused ? "DIJEDA" : "BERJALAN"
        );

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Text("[W/A/S/D]  Gerak kamera");
        ImGui::Text("[Mouse]    Arahkan kamera");
        ImGui::Text("[Scroll]   Zoom in/out");
        ImGui::Text("[P]        Pause/Resume");
        ImGui::Text("[UP/DOWN]  Kecepatan +/-");
        ImGui::Text("[Klik LMB] Pilih objek");
        ImGui::Text("[ESC]      Keluar");

        ImGui::End();

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // =========================================================
    // CLEANUP
    // =========================================================
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    for (unsigned int vao : orbitVAOs) glDeleteVertexArrays(1, &vao);
    for (unsigned int vbo : orbitVBOs) glDeleteBuffers(1, &vbo);
    glDeleteVertexArrays(1, &skyboxVAO);
    glDeleteBuffers(1, &skyboxVBO);
    glDeleteVertexArrays(1, &crosshairVAO);
    glDeleteBuffers(1, &crosshairVBO);
    glDeleteTextures(1, &cubemapTexture);

    glfwTerminate();
    return 0;
}

// =========================================================
// CALLBACKS
// =========================================================
void processInput(GLFWwindow* window)
{
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        camera.ProcessKeyboard(FORWARD,  deltaTime);
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        camera.ProcessKeyboard(BACKWARD, deltaTime);
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        camera.ProcessKeyboard(LEFT,     deltaTime);
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        camera.ProcessKeyboard(RIGHT,    deltaTime);

    // Arrow UP/DOWN → naikkan/turunkan kecepatan simulasi
    // Menggunakan debounce agar tidak berubah terlalu cepat saat ditahan
    static bool upPressed   = false;
    static bool downPressed = false;

    if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS)
    {
        if (!upPressed)
        {
            upPressed  = true;
            timeScale  = glm::clamp(timeScale + 0.25f, 0.01f, 5.0f);
            std::cout << "[INFO] Kecepatan simulasi: " << timeScale << "x" << std::endl;
        }
    }
    else { upPressed = false; }

    if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS)
    {
        if (!downPressed)
        {
            downPressed = true;
            timeScale   = glm::clamp(timeScale - 0.25f, 0.01f, 5.0f);
            std::cout << "[INFO] Kecepatan simulasi: " << timeScale << "x" << std::endl;
        }
    }
    else { downPressed = false; }
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    glViewport(0, 0, width, height);
}

void mouse_callback(GLFWwindow* window, double xposIn, double yposIn)
{
    float xpos = static_cast<float>(xposIn);
    float ypos = static_cast<float>(yposIn);

    if (firstMouse)
    {
        lastX = xpos; lastY = ypos;
        firstMouse = false;
    }

    float xoffset =  xpos - lastX;
    float yoffset =  lastY - ypos;
    lastX = xpos;
    lastY = ypos;

    camera.ProcessMouseMovement(xoffset, yoffset);
}

void scroll_callback(GLFWwindow* window, double xoffset, double yoffset)
{
    camera.ProcessMouseScroll(static_cast<float>(yoffset));
}