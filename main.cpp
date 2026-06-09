#include <iostream>
#include <string>
#include <assert.h>
#include <fstream>
#include <sstream>
#include <vector>

using namespace std;

#include <glad/glad.h>

#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include "Camera.h"

void key_callback(GLFWwindow *window, int key, int scancode, int action, int mode);
int setupShader(const GLchar *vshader, const GLchar *fshader);
int loadSimpleOBJ(string filePATH, int &nVertices);
int loadTexture(string filePath, int &imgWidth, int &imgHeight);
unsigned int loadCubemap(vector<std::string> faces);
int setupCubemap(float scaleFactor);

const GLuint WIDTH = 800, HEIGHT = 600;


const GLchar *vertexShaderSource = R"glsl(
#version 450
layout (location = 0) in vec3 position;
layout (location = 1) in vec3 color;
layout (location = 2) in vec3 normal;
layout (location = 3) in vec2 texc;

uniform mat4 model;
uniform mat4 projection;
uniform mat4 view;

out vec3 fragPos;
out vec3 fragNormal;
out vec2 texcoord;

void main()
{
    gl_Position = projection * view * model * vec4(position, 1.0);
    fragPos     = vec3(model * vec4(position, 1.0));
    fragNormal  = mat3(transpose(inverse(model))) * normal;
    texcoord    = vec2(texc.s, 1.0 - texc.t);
}
)glsl";

const GLchar *fragmentShaderSource = R"glsl(
#version 450

in vec3 fragPos;
in vec3 fragNormal;
in vec2 texcoord;

uniform sampler2D texBuffer;
uniform samplerCube skybox;

// Propriedades do material (Phong)
uniform float ka;
uniform float kd;
uniform float ks;
uniform float q;

// Luz
uniform vec3 lightPos;
uniform vec3 lightColor;

// Posicao da camera (necessaria para reflexao e especular)
uniform vec3 cameraPos;

// Fator de refletividade: 0 = apenas Phong, 1 = espelho perfeito
uniform float reflectivity;

out vec4 color;

void main()
{
    vec3 N = normalize(fragNormal);
    vec3 L = normalize(lightPos - fragPos);
    // Vetor do fragmento ate a camera
    vec3 V = normalize(cameraPos - fragPos);

    // --- Phong ---
    vec3 ambient  = ka * lightColor;

    float diff    = max(dot(N, L), 0.0);
    vec3 diffuse  = kd * diff * lightColor;

    vec3 R_light  = reflect(-L, N);
    float spec    = pow(max(dot(V, R_light), 0.0), q);
    vec3 specular = ks * spec * lightColor;

    vec4 texColor  = texture(texBuffer, texcoord);
    vec4 phongColor = (vec4(ambient, 1.0) + vec4(diffuse, 1.0)) * texColor + vec4(specular, 1.0);

    // --- Reflexao do Cubemap ---
    // Vetor de incidencia = do olho ao fragmento
    vec3 I = normalize(fragPos - cameraPos);
    vec3 R = reflect(I, N);
    vec4 envColor = texture(skybox, R);

    // --- Mix: interpola Phong <-> Reflexao ---
    color = mix(phongColor, envColor, reflectivity);
}
)glsl";


const GLchar *vShaderSkybox = R"glsl(
#version 450
layout (location = 0) in vec3 aPos;
out vec3 TexCoords;
uniform mat4 projection;
uniform mat4 view;
void main()
{
    TexCoords   = aPos;
    gl_Position = projection * view * vec4(aPos, 1.0);
}
)glsl";

const GLchar *fShaderSkybox = R"glsl(
#version 450
out vec4 FragColor;
in vec3 TexCoords;
uniform samplerCube skybox;
void main()
{
    FragColor = texture(skybox, TexCoords);
}
)glsl";


bool rotateX = false, rotateY = false, rotateZ = false;
bool perspective = true;


float reflectivity = 0.5f;

Camera camera(glm::vec3(0.0, 0.0, 3.0), glm::vec3(0.0, 1.0, 0.0), -90.0, 0.0);
float deltaTime = 0.0f;
float lastFrame = 0.0f;

struct Mesh {
    GLuint VAO;
    int    nVertices;
    GLuint texID;
};


int main()
{
    glfwInit();
    GLFWwindow *window = glfwCreateWindow(WIDTH, HEIGHT, "Environment Mapping - Grau B", nullptr, nullptr);
    glfwMakeContextCurrent(window);
    glfwSetKeyCallback(window, key_callback);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cout << "Failed to initialize GLAD" << std::endl;
        return -1;
    }

    const GLubyte *renderer = glGetString(GL_RENDERER);
    const GLubyte *version  = glGetString(GL_VERSION);
    cout << "Renderer: " << renderer << endl;
    cout << "OpenGL version: " << version << endl;
    cout << "Controles:" << endl;
    cout << "  WASD         - mover camera" << endl;
    cout << "  X / Y / Z    - rotacionar objeto" << endl;
    cout << "  + / -        - aumentar/diminuir refletividade" << endl;
    cout << "  P            - alternar perspectiva/ortografica" << endl;
    cout << "  ESC          - sair" << endl;

    int width, height;
    glfwGetFramebufferSize(window, &width, &height);
    glViewport(0, 0, width, height);

    GLuint shaderID       = setupShader(vertexShaderSource, fragmentShaderSource);
    GLuint skyboxShaderID = setupShader(vShaderSkybox, fShaderSkybox);

    glm::mat4 projection = glm::perspective(glm::radians(45.0f), (float)WIDTH / (float)HEIGHT, 0.1f, 100.0f);
    glm::mat4 model      = glm::mat4(1.0f);

    glUseProgram(shaderID);
    glUniformMatrix4fv(glGetUniformLocation(shaderID, "model"),      1, GL_FALSE, glm::value_ptr(model));
    glUniformMatrix4fv(glGetUniformLocation(shaderID, "projection"), 1, GL_FALSE, glm::value_ptr(projection));

    
    glUniform1f(glGetUniformLocation(shaderID, "ka"), 0.2f);
    glUniform1f(glGetUniformLocation(shaderID, "kd"), 0.6f);
    glUniform1f(glGetUniformLocation(shaderID, "ks"), 0.5f);
    glUniform1f(glGetUniformLocation(shaderID, "q"),  32.0f);

    glm::vec3 lightPos   = glm::vec3(2.0f, 5.0f, 2.0f);
    glm::vec3 lightColor = glm::vec3(1.0f, 1.0f, 1.0f);
    glUniform3f(glGetUniformLocation(shaderID, "lightPos"),   lightPos.x,   lightPos.y,   lightPos.z);
    glUniform3f(glGetUniformLocation(shaderID, "lightColor"), lightColor.x, lightColor.y, lightColor.z);

    glUniform1f(glGetUniformLocation(shaderID, "reflectivity"), reflectivity);

    glUniform1i(glGetUniformLocation(shaderID, "texBuffer"), 0);
    glUniform1i(glGetUniformLocation(shaderID, "skybox"),    1);

    glEnable(GL_DEPTH_TEST);

    Mesh m;
    m.VAO = loadSimpleOBJ("../assets/Modelos3D/SuzanneSubdiv1.obj", m.nVertices);
    if (m.VAO == (GLuint)-1) {
        // Tenta caminho alternativo (execucao a partir da pasta do executavel)
        m.VAO = loadSimpleOBJ("Suzanne.obj", m.nVertices);
    }

    int imgW, imgH;
    m.texID = loadTexture("../src/HelloCubemap/Suzanne.png", imgW, imgH);
    if (m.texID == (GLuint)-1)
        m.texID = loadTexture("Suzanne.png", imgW, imgH);

    vector<string> faces = {
        "../src/HelloCubemap/skybox/right.jpg",
        "../src/HelloCubemap/skybox/left.jpg",
        "../src/HelloCubemap/skybox/top.jpg",
        "../src/HelloCubemap/skybox/bottom.jpg",
        "../src/HelloCubemap/skybox/front.jpg",
        "../src/HelloCubemap/skybox/back.jpg"
    };
    GLuint skyboxTexID = loadCubemap(faces);
    GLuint skyboxVAO   = setupCubemap(5.0f);

    glUseProgram(skyboxShaderID);
    glUniformMatrix4fv(glGetUniformLocation(skyboxShaderID, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
    glUniform1i(glGetUniformLocation(skyboxShaderID, "skybox"), 0);

    while (!glfwWindowShouldClose(window))
    {
        float currentFrame = (float)glfwGetTime();
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        glfwPollEvents();

        glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) camera.processKeyboard("FORWARD",  deltaTime);
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) camera.processKeyboard("BACKWARD", deltaTime);
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) camera.processKeyboard("LEFT",     deltaTime);
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) camera.processKeyboard("RIGHT",    deltaTime);

        glm::mat4 view = camera.getViewMatrix();

        
        if (perspective)
            projection = glm::perspective(glm::radians(45.0f), (float)WIDTH / (float)HEIGHT, 0.1f, 100.0f);
        else
            projection = glm::ortho(-3.0, 3.0, -3.0, 3.0, 0.1, 100.0);

        float angle = currentFrame;
        model = glm::mat4(1.0f);
        model = glm::rotate(model, glm::radians(180.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        if      (rotateX) model = glm::rotate(model, angle, glm::vec3(1.0f, 0.0f, 0.0f));
        else if (rotateY) model = glm::rotate(model, angle, glm::vec3(0.0f, 1.0f, 0.0f));
        else if (rotateZ) model = glm::rotate(model, angle, glm::vec3(0.0f, 0.0f, 1.0f));


        glDepthMask(GL_FALSE);
        glUseProgram(skyboxShaderID);

        glm::mat4 viewSkybox = glm::mat4(glm::mat3(view));
        glUniformMatrix4fv(glGetUniformLocation(skyboxShaderID, "view"),       1, GL_FALSE, glm::value_ptr(viewSkybox));
        glUniformMatrix4fv(glGetUniformLocation(skyboxShaderID, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_CUBE_MAP, skyboxTexID);
        glBindVertexArray(skyboxVAO);
        glDrawArrays(GL_TRIANGLES, 0, 36);
        glDepthMask(GL_TRUE);

        glUseProgram(shaderID);
        glUniformMatrix4fv(glGetUniformLocation(shaderID, "model"),      1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix4fv(glGetUniformLocation(shaderID, "view"),       1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(shaderID, "projection"), 1, GL_FALSE, glm::value_ptr(projection));

        glUniform3f(glGetUniformLocation(shaderID, "cameraPos"),
                    camera.position.x, camera.position.y, camera.position.z);

        glUniform1f(glGetUniformLocation(shaderID, "reflectivity"), reflectivity);


        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, m.texID);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_CUBE_MAP, skyboxTexID);

        glBindVertexArray(m.VAO);
        glDrawArrays(GL_TRIANGLES, 0, m.nVertices);
        glBindVertexArray(0);

        glfwSwapBuffers(window);
    }

    glDeleteVertexArrays(1, &m.VAO);
    glfwTerminate();
    return 0;
}



void key_callback(GLFWwindow *window, int key, int scancode, int action, int mode)
{
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
        glfwSetWindowShouldClose(window, GL_TRUE);

    if (key == GLFW_KEY_X && action == GLFW_PRESS) { rotateX = true;  rotateY = false; rotateZ = false; }
    if (key == GLFW_KEY_Y && action == GLFW_PRESS) { rotateX = false; rotateY = true;  rotateZ = false; }
    if (key == GLFW_KEY_Z && action == GLFW_PRESS) { rotateX = false; rotateY = false; rotateZ = true;  }
    if (key == GLFW_KEY_P && action == GLFW_PRESS) { perspective = !perspective; }

    if (key == GLFW_KEY_EQUAL && (action == GLFW_PRESS || action == GLFW_REPEAT)) {
        reflectivity = glm::min(reflectivity + 0.05f, 1.0f);
        cout << "Refletividade: " << reflectivity << endl;
    }
    if (key == GLFW_KEY_MINUS && (action == GLFW_PRESS || action == GLFW_REPEAT)) {
        reflectivity = glm::max(reflectivity - 0.05f, 0.0f);
        cout << "Refletividade: " << reflectivity << endl;
    }
}




int setupShader(const GLchar *vshader, const GLchar *fshader)
{
    GLuint vertexShader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertexShader, 1, &vshader, NULL);
    glCompileShader(vertexShader);
    GLint success; GLchar infoLog[512];
    glGetShaderiv(vertexShader, GL_COMPILE_STATUS, &success);
    if (!success) { glGetShaderInfoLog(vertexShader, 512, NULL, infoLog); cout << "VERTEX ERROR:\n" << infoLog << endl; }

    GLuint fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragmentShader, 1, &fshader, NULL);
    glCompileShader(fragmentShader);
    glGetShaderiv(fragmentShader, GL_COMPILE_STATUS, &success);
    if (!success) { glGetShaderInfoLog(fragmentShader, 512, NULL, infoLog); cout << "FRAGMENT ERROR:\n" << infoLog << endl; }

    GLuint shaderProgram = glCreateProgram();
    glAttachShader(shaderProgram, vertexShader);
    glAttachShader(shaderProgram, fragmentShader);
    glLinkProgram(shaderProgram);
    glGetProgramiv(shaderProgram, GL_LINK_STATUS, &success);
    if (!success) { glGetProgramInfoLog(shaderProgram, 512, NULL, infoLog); cout << "LINK ERROR:\n" << infoLog << endl; }

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);
    return shaderProgram;
}

int loadSimpleOBJ(string filePATH, int &nVertices)
{
    std::vector<glm::vec3> vertices;
    std::vector<glm::vec2> texCoords;
    std::vector<glm::vec3> normals;
    std::vector<GLfloat>   vBuffer;
    glm::vec3 color = glm::vec3(1.0f, 0.0f, 0.0f);

    std::ifstream arqEntrada(filePATH.c_str());
    if (!arqEntrada.is_open()) {
        std::cerr << "Erro ao abrir: " << filePATH << std::endl;
        return -1;
    }
    std::string line;
    while (std::getline(arqEntrada, line)) {
        std::istringstream ssline(line);
        std::string word;
        ssline >> word;
        if (word == "v") {
            glm::vec3 v; ssline >> v.x >> v.y >> v.z; vertices.push_back(v);
        } else if (word == "vt") {
            glm::vec2 vt; ssline >> vt.s >> vt.t; texCoords.push_back(vt);
        } else if (word == "vn") {
            glm::vec3 n; ssline >> n.x >> n.y >> n.z; normals.push_back(n);
        } else if (word == "f") {
            while (ssline >> word) {
                int vi = 0, ti = 0, ni = 0;
                std::istringstream ss(word); std::string idx;
                if (std::getline(ss, idx, '/')) vi = !idx.empty() ? std::stoi(idx) - 1 : 0;
                if (std::getline(ss, idx, '/')) ti = !idx.empty() ? std::stoi(idx) - 1 : 0;
                if (std::getline(ss, idx))      ni = !idx.empty() ? std::stoi(idx) - 1 : 0;
                vBuffer.push_back(vertices[vi].x);  vBuffer.push_back(vertices[vi].y);  vBuffer.push_back(vertices[vi].z);
                vBuffer.push_back(color.r);          vBuffer.push_back(color.g);          vBuffer.push_back(color.b);
                vBuffer.push_back(normals[ni].x);   vBuffer.push_back(normals[ni].y);   vBuffer.push_back(normals[ni].z);
                vBuffer.push_back(texCoords[ti].s); vBuffer.push_back(texCoords[ti].t);
            }
        }
    }
    arqEntrada.close();

    GLuint VBO, VAO;
    glGenBuffers(1, &VBO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, vBuffer.size() * sizeof(GLfloat), vBuffer.data(), GL_STATIC_DRAW);
    glGenVertexArrays(1, &VAO);
    glBindVertexArray(VAO);



    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 11 * sizeof(GLfloat), (GLvoid *)0);
    glEnableVertexAttribArray(0);


    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 11 * sizeof(GLfloat), (GLvoid *)(3 * sizeof(GLfloat)));
    glEnableVertexAttribArray(1);

    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 11 * sizeof(GLfloat), (GLvoid *)(6 * sizeof(GLfloat)));
    glEnableVertexAttribArray(2);


    glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, 11 * sizeof(GLfloat), (GLvoid *)(9 * sizeof(GLfloat)));
    glEnableVertexAttribArray(3);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
    nVertices = (int)(vBuffer.size() / 11);
    return VAO;
}

int loadTexture(string filePath, int &imgWidth, int &imgHeight)
{
    GLuint texID;
    glGenTextures(1, &texID);
    glBindTexture(GL_TEXTURE_2D, texID);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    int width, height, nrChannels;
    unsigned char *data = stbi_load(filePath.c_str(), &width, &height, &nrChannels, 0);
    if (data) {
        imgWidth = width; imgHeight = height;
        GLenum fmt = (nrChannels == 3) ? GL_RGB : GL_RGBA;
        glTexImage2D(GL_TEXTURE_2D, 0, fmt, width, height, 0, fmt, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
        stbi_image_free(data);
        glBindTexture(GL_TEXTURE_2D, 0);
        return texID;
    } else {
        std::cout << "Failed to load texture: " << filePath << std::endl;
        return -1;
    }
}

unsigned int loadCubemap(vector<std::string> faces)
{
    unsigned int textureID;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_CUBE_MAP, textureID);
    int width, height, nrChannels;
    for (unsigned int i = 0; i < faces.size(); i++) {
        unsigned char *data = stbi_load(faces[i].c_str(), &width, &height, &nrChannels, 0);
        if (data) {
            glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, data);
            stbi_image_free(data);
        } else {
            std::cout << "Cubemap tex failed: " << faces[i] << std::endl;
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

int setupCubemap(float s)
{
    float v[] = {
        -s, s,-s,  -s,-s,-s,   s,-s,-s,   s,-s,-s,   s, s,-s,  -s, s,-s,
        -s,-s, s,  -s,-s,-s,  -s, s,-s,  -s, s,-s,  -s, s, s,  -s,-s, s,
         s,-s,-s,   s,-s, s,   s, s, s,   s, s, s,   s, s,-s,   s,-s,-s,
        -s,-s, s,  -s, s, s,   s, s, s,   s, s, s,   s,-s, s,  -s,-s, s,
        -s, s,-s,   s, s,-s,   s, s, s,   s, s, s,  -s, s, s,  -s, s,-s,
        -s,-s,-s,  -s,-s, s,   s,-s,-s,   s,-s,-s,  -s,-s, s,   s,-s, s
    };
    unsigned int VAO, VBO;
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(v), v, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void *)0);
    return VAO;
}
