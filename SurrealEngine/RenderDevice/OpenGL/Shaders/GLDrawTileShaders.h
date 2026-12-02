#pragma once

#include <string>

#ifdef EMSCRIPTEN
const std::string drawTileVertexShaderCode =
    R"(#version 300 es
in vec4 vertex;
in vec2 uvIn;
out vec2 uvOut;
void main() {
    gl_Position = vertex;
    uvOut = uvIn;
})";

const std::string drawTileFragmentShaderCode =
    R"(#version 300 es
precision mediump float;
in vec2 uvOut;
uniform sampler2D textureSampler;
uniform vec4 colorModulation;
uniform bool alphaTest;
out vec4 fragmentColor;
void main() {
    vec4 texel = texture(textureSampler, uvOut) * colorModulation;
    if (alphaTest && texel.a < 0.5) discard;
    fragmentColor = texel;
})";
#else
const std::string drawTileVertexShaderCode =
    R"(#version 100
attribute vec4 vertex;
attribute vec2 uvIn;
varying vec2 uvOut;
void main() {
    gl_Position = vertex;
    uvOut = uvIn;
})";

const std::string drawTileFragmentShaderCode = 
    R"(#version 100
    precision mediump int;
    precision mediump float;
    precision mediump sampler2D;
    precision mediump samplerCube;
    varying mediump vec2 uvOut;
    uniform sampler2D texture;
    uniform vec4 colorModulation;
    uniform bool alphaTest;
    void main() {
        vec4 outColor = texture2D(texture, uvOut) * colorModulation;
        if (alphaTest && outColor.a < 0.5) discard;
        gl_FragColor = outColor;
    })";
#endif
    