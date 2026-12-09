#include "utils.h"
#include <stdexcept>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <stdexcept>
#include "shaders/Common/SSBOBindings.h"

UINT32 lCounts[1] = {};
UINT32 nOffset[1] = {};
UINT32 pcount = 0;
UINT32 rootOffset = 0;


namespace ShaderLoader
{
    namespace fs = std::filesystem;

    inline std::string trim(const std::string& str)
    {
        const auto first = str.find_first_not_of(" \t");

        if (first == std::string::npos)
            return "";

        const auto last = str.find_last_not_of(" \t");

        return str.substr(first, last - first + 1);
    }

    inline std::string expandIncludes(const fs::path& filepath, std::vector<fs::path>& includeStack)
    {
        const fs::path path = fs::weakly_canonical(filepath);

        // Detect circular includes.
        if (std::find(includeStack.begin(),
            includeStack.end(),
            path) != includeStack.end())
        {
            throw std::runtime_error(
                "Circular shader include detected: " + path.string()
            );
        }

        std::ifstream file(path);

        if (!file.is_open())
        {
            throw std::runtime_error(
                "Failed to open shader: " + path.string()
            );
        }

        includeStack.push_back(path);

        std::stringstream output;
        std::string line;

        std::size_t lineNumber = 0;

        while (std::getline(file, line))
        {
            ++lineNumber;

            const std::string stripped = trim(line);

            // Check for #include directive.
            if (stripped.rfind("#include", 0) == 0)
            {
                const auto firstQuote = stripped.find('"');
                const auto lastQuote = stripped.find('"', firstQuote + 1);

                if (firstQuote == std::string::npos ||
                    lastQuote == std::string::npos)
                {
                    throw std::runtime_error(
                        "Invalid include directive in " +
                        path.string() + ":" + std::to_string(lineNumber)
                    );
                }

                const std::string includeName =
                    stripped.substr(
                        firstQuote + 1,
                        lastQuote - firstQuote - 1
                    );

                // Resolve relative to the current shader.
                const fs::path includePath =
                    path.parent_path() / includeName;

                // Expand the included file.
                output << "\n#line 1\n";

                output << expandIncludes(
                    includePath,
                    includeStack
                );

                // Restore the parent shader's line numbering.
                output << "\n#line " << (lineNumber + 1) << "\n";
            }
            else
            {
                output << line << '\n';
            }
        }

        includeStack.pop_back();

        return output.str();
    }

    inline std::string loadShaderSource(const fs::path& filepath)
    {
        std::vector<fs::path> includeStack;
        std::string str = expandIncludes(filepath, includeStack);
        
        std::ofstream outFile("C:\\Users\\Thomas (Purdue)\\Documents\\debug.txt");

        

        // Write the string to the file
        outFile << str;

        // Close the file (also happens automatically when outFile goes out of scope)
        outFile.close();

        return str;
    }
}


//std::string loadShaderSource(const std::string& filePath) {
//    return ShaderLoader::loadShaderSource(filePath);
//    //std::ifstream file(filePath, std::ios::binary);
//    //if (!file)
//    //    throw std::runtime_error("Could not open shader: " + filePath);
//    //return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
//}

GLuint compileShaderFile(GLenum type, const std::string& filename) {
    const std::string source = ShaderLoader::loadShaderSource(filename);
    const char* sourceText = source.c_str();
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &sourceText, nullptr);
    glCompileShader(shader);

    GLint success = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        GLint length = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
        std::string log(static_cast<std::size_t>(length), '\0');
        glGetShaderInfoLog(shader, length, nullptr, log.data());
        glDeleteShader(shader);
        throw std::runtime_error("Shader compilation failed for " + filename + ":\n" + log);
    }
    return shader;
}

GLuint linkShaderProgram(std::vector<GLuint>& shaders) {
    GLuint program = glCreateProgram();
    for (GLuint shader : shaders)
        glAttachShader(program, shader);
    glLinkProgram(program);

    GLint success = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (!success) {
        GLint length = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
        std::string log(static_cast<std::size_t>(length), '\0');
        glGetProgramInfoLog(program, length, nullptr, log.data());
        glDeleteProgram(program);
        throw std::runtime_error("Program linking failed:\n" + log);
    }
    return program;
}

void createBuffer(GLuint& buffer, GLsizeiptr size, const void* data) {
    glGenBuffers(1, &buffer);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, buffer);
    glBufferData(GL_SHADER_STORAGE_BUFFER, size, data, GL_DYNAMIC_COPY);
}

void bindMainBuffers(const StorageBuffers& buffers, GLuint particleInput, GLuint mortonInput) {
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_PARTICLE_NUMBER,    buffers.particleNumber);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_PARTICLE_INPUT,     buffers.particleBuffers[particleInput]);      // Bind the input particle buffer
	glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_PARTICLE_OUTPUT,    buffers.particleBuffers[1 - particleInput]);  // Output particle buffer (for sorting)
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_AABB,               buffers.aabbBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_MORTON_INPUT,       buffers.mortonBuffer[mortonInput]);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_MORTON_OUTPUT,      buffers.mortonBuffer[1 - mortonInput]);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_INODE,              buffers.inodeBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_OCTNODE,            buffers.octnodeBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_SCAN_OFFSET,        buffers.scanBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_MOMENTS,            buffers.momentBuffer);
    //glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_AABB_PARTIAL_BUFFER, buffers.aabbPartial);
    //glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_MOMENT_BUFFER, buffers.momentBuffer);
    //glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_SCAN_BUFFER, buffers.scanBuffer);
}

void errorCallback(int error, const char* description) {
    std::cerr << "GLFW error " << error << ": "
              << (description ? description : "Unknown error") << '\n';
}

void keyCallback(GLFWwindow* currentWindow, int key, int, int action, int) {
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
        glfwSetWindowShouldClose(currentWindow, GLFW_TRUE);
}

void framebufferSizeCallback(GLFWwindow*, int width, int height) {
    glViewport(0, 0, width, height);
}
