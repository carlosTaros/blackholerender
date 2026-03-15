#pragma once

#include <glad/glad.h>
#include <iostream>
#include <vector>
#include "../shader.h"

class PostProcessor {
public:
    unsigned int pingPongFBO[2];
    unsigned int pingPongColorbuffers[2];
    
    Shader* bloomThresholdShader;
    Shader* blurShader;
    Shader* finalShader;
    
    int width, height;

    PostProcessor(int w, int h) : width(w), height(h) {
        // Initialize Framebuffers
        glGenFramebuffers(2, pingPongFBO);
        glGenTextures(2, pingPongColorbuffers);
        
        for (unsigned int i = 0; i < 2; i++) {
            glBindFramebuffer(GL_FRAMEBUFFER, pingPongFBO[i]);
            glBindTexture(GL_TEXTURE_2D, pingPongColorbuffers[i]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, width, height, 0, GL_RGB, GL_FLOAT, NULL);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); 
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, pingPongColorbuffers[i], 0);
            
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
                std::cout << "Framebuffer not complete!" << std::endl;
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        
        bloomThresholdShader = nullptr;
        blurShader = nullptr;
        finalShader = nullptr;
    }

    void initShaders(const char* vPath, const char* thresholdF, const char* blurF, const char* finalF) {
        bloomThresholdShader = new Shader(vPath, thresholdF);
        blurShader = new Shader(vPath, blurF);
        finalShader = new Shader(vPath, finalF);
        
        blurShader->use();
        blurShader->setInt("image", 0);
        
        finalShader->use();
        finalShader->setInt("scene", 0);
        finalShader->setInt("bloomBlur", 1);
    }

    void process(unsigned int sceneTexture, unsigned int quadVAO) {
        if (!bloomThresholdShader || !blurShader) return;

        // Clear bloom buffer to black
        glBindFramebuffer(GL_FRAMEBUFFER, pingPongFBO[0]);
        glClear(GL_COLOR_BUFFER_BIT);

        // Disable Bloom for performance (User Request)
        bool enableBloom = true;
        if (!enableBloom) {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            return;
        }

        // 1. Extract Brightness to pingPongFBO[0]
        // glBindFramebuffer(GL_FRAMEBUFFER, pingPongFBO[0]); // Already bound above
        // glClear(GL_COLOR_BUFFER_BIT); // Already cleared
        bloomThresholdShader->use();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, sceneTexture);
        glBindVertexArray(quadVAO);
        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
        
        // 2. Gaussian Blur
        bool horizontal = true;
        bool first_iteration = true;
        int amount = 10; // 10 passes = 5 Horizontal + 5 Vertical
        blurShader->use();
        
        for (unsigned int i = 0; i < amount; i++)
        {
            // FBO[0] has initial bright image.
            // i=0 (Horiz): Read FBO[0], Write FBO[1].
            // i=1 (Vert):  Read FBO[1], Write FBO[0].
            // ...
            // i=9 (Vert):  Read FBO[1], Write FBO[0].
            
            int writeIdx = horizontal ? 1 : 0;
            // If writeIdx=1, we write to FBO[1]. We must read from FBO[0].
            // If writeIdx=0, we write to FBO[0]. We must read from FBO[1].
            
            glBindFramebuffer(GL_FRAMEBUFFER, pingPongFBO[writeIdx]);
            blurShader->setInt("horizontal", horizontal);
            
            glActiveTexture(GL_TEXTURE0);
            // On first iteration, we always read from FBO[0] (extracted brightness).
            // Subsequent iterations read from the 'other' buffer.
            unsigned int texToRead = first_iteration ? pingPongColorbuffers[0] : pingPongColorbuffers[!horizontal ? 1 : 0];
            glBindTexture(GL_TEXTURE_2D, texToRead);
            
            glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
            
            horizontal = !horizontal;
            if (first_iteration)
                first_iteration = false;
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void render(unsigned int sceneTexture, unsigned int quadVAO) {
        if (!finalShader) return;

        // Default framebuffer
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        
        finalShader->use();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, sceneTexture);
        glActiveTexture(GL_TEXTURE1);
        
        // After 10 iterations (even), the last write was to FBO[0] (Vertical).
        // So the blurred result is in pingPongColorbuffers[0].
        glBindTexture(GL_TEXTURE_2D, pingPongColorbuffers[0]);
        
        glBindVertexArray(quadVAO);
        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
    }
};
