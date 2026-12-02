#pragma once

#include <string>

#ifdef EMSCRIPTEN
const std::string drawComplexSurfaceVertexShadersCode =
    R"(#version 300 es
in vec4 vertex;
in vec2 uvIn;
in vec2 lightmapUVIn;
in vec4 colorIn;
out vec2 uvOut;
out vec2 lightmapUVOut;
out vec4 colorOut;
uniform mat4 objectToProjectionMatrix;
void main() {
    gl_Position = objectToProjectionMatrix * vertex;
    uvOut = uvIn;
    lightmapUVOut = lightmapUVIn;
    colorOut = colorIn;
})";

const std::string drawComplexSurfaceFragmentShadersCode =
    R"(#version 300 es
precision mediump float;
in vec2 uvOut;
in vec2 lightmapUVOut;
in vec4 colorOut;
uniform sampler2D textureSampler;
uniform sampler2D lightmapSampler;
uniform bool alphaTest;
uniform bool hasLightmap;
uniform float lightmapMultiplier;
out vec4 fragmentColor;
void main() {
    vec4 texel = texture(textureSampler, uvOut) * colorOut;
    if (alphaTest && texel.a < 0.5) discard;
    if (hasLightmap) {
        vec3 illumination = clamp(texture(lightmapSampler, lightmapUVOut).rgb, vec3(0.0), vec3(1.0));
        texel.rgb *= illumination * lightmapMultiplier;
    }
    fragmentColor = texel;
})";
#else
const std::string drawComplexSurfaceVertexShadersCode =
    R"(#version 100
attribute vec4 vertex;
attribute vec2 uvIn;
attribute vec2 lightmapUVIn;
attribute vec4 colorIn;
varying vec2 uvOut;
varying vec2 lightmapUVOut;
varying vec4 colorOut;
uniform mat4 objectToProjectionMatrix;
void main() {
    gl_Position = objectToProjectionMatrix * vertex;
    uvOut = uvIn;
    lightmapUVOut = lightmapUVIn;
    colorOut = colorIn;
})";

const std::string drawComplexSurfaceFragmentShadersCode = 
    R"(#version 100
    precision mediump int;
    precision mediump float;
    precision mediump sampler2D;
    precision mediump samplerCube;
    varying mediump vec2 uvOut;
    varying mediump vec2 lightmapUVOut;
    varying mediump vec4 colorOut;
    uniform sampler2D texture;
    uniform sampler2D lightmapSampler;
    uniform bool alphaTest;
    uniform bool hasLightmap;
    uniform float lightmapMultiplier;
    void main() {
        vec4 outColor = texture2D(texture, uvOut) * colorOut;
        if (alphaTest && outColor.a < 0.5) discard;
        if (hasLightmap) {
            vec3 illumination = clamp(texture2D(lightmapSampler, lightmapUVOut).rgb, 0.0, 1.0);
            outColor.rgb *= illumination * lightmapMultiplier;
        }
        gl_FragColor = outColor;
    })";
#endif
    