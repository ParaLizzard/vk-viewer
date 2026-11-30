// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// mesh.vert
// Standard vertex shader for processing vertices

#version 460 core

layout (location = 0) in vec3 aPos;

void main(){
    gl_Position = vec4(aPos, 1.f);
}