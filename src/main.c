#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <GLFW/glfw3.h>
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h> /* GL_BLEND_COLOR sabiti için */

#define W 128
#define H 128

/* ---- Basit VS/FS (ES 2.0) ---- */
static const char* VS_SRC =
    "attribute vec2 aPos;\n"
    "void main(){ gl_Position = vec4(aPos, 0.0, 1.0); }\n";

static const char* FS_SRC =
    "precision mediump float;\n"
    "uniform vec4 uColor;\n"
    "void main(){ gl_FragColor = uColor; }\n";

/* Tam ekran quad (-1..1) */
static const GLfloat QUAD[] = {
    -1.f, -1.f,  1.f, -1.f,  1.f,  1.f,  -1.f,  1.f
};
static const GLushort IDX[] = { 0,1,2,  2,3,0 };

static void die(const char* m){ fprintf(stderr, "%s\n", m); exit(EXIT_FAILURE); }

static GLuint compile(GLenum type, const char* src){
    GLuint s = glCreateShader(type);
    glShaderSource(s,1,&src,NULL);
    glCompileShader(s);
    GLint ok=0; glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
    if(!ok){ char log[1024]; glGetShaderInfoLog(s,1024,NULL,log);
        fprintf(stderr,"Shader compile error:\n%s\n",log); die("compile fail"); }
    return s;
}
static GLuint makeProgram(const char* vs, const char* fs){
    GLuint v=compile(GL_VERTEX_SHADER,vs), f=compile(GL_FRAGMENT_SHADER,fs);
    GLuint p=glCreateProgram(); glAttachShader(p,v); glAttachShader(p,f); glLinkProgram(p);
    GLint ok=0; glGetProgramiv(p,GL_LINK_STATUS,&ok);
    if(!ok){ char log[1024]; glGetProgramInfoLog(p,1024,NULL,log);
        fprintf(stderr,"Program link error:\n%s\n",log); die("link fail"); }
    /* SC’de silme yapma; burada bırakıyoruz */
    return p;
}

/* ES2 context (GLFW) */
static GLFWwindow* init_context(void){
    if(!glfwInit()) die("GLFW init failed");
    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    GLFWwindow* win = glfwCreateWindow(640,480,"TC5 - HLR4/HLR5 (ES2)",NULL,NULL);
    if(!win){ glfwTerminate(); die("Window create failed"); }
    glfwMakeContextCurrent(win);
    printf("OpenGL ES 2.0 context ready.\n");
    return win;
}

/* FBO + Renderbuffer (RGBA4: ES2’de zorunlu renderable) */
static void make_fbo(GLuint* fbo, GLuint* rbo){
    glGenFramebuffers(1,fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, *fbo);

    glGenRenderbuffers(1,rbo);
    glBindRenderbuffer(GL_RENDERBUFFER, *rbo);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA4, W, H);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, *rbo);

    GLenum st = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if(st != GL_FRAMEBUFFER_COMPLETE) die("FBO not complete");
}

/* Tek renk çiz (off-screen FBO’ya) */
static void draw_color(GLuint prog, GLint aPos, GLint uColor, GLfloat r,GLfloat g,GLfloat b,GLfloat a){
    glViewport(0,0,W,H);
    glClearColor(0,0,0,1);
    glClear(GL_COLOR_BUFFER_BIT);

    glUseProgram(prog);
    glUniform4f(uColor, r,g,b,a);

    glDisable(GL_DITHER); /* bit-eşitlik için */
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, IDX);
}

/* Tam frame okuma */
static void read_frame(unsigned char* outRGBA){
    glReadPixels(0,0,W,H,GL_RGBA,GL_UNSIGNED_BYTE,outRGBA);
}

/* Basit yakınlık karşılaştırma (HLR-5 ek kontrolü için) */
static int approx(float a,float b,float eps){ return (a>b? a-b:b-a) <= eps; }

/* ---- MAIN: TC-5 ve (ek) HLR-5 kontrolü ---- */
int main(void){
    GLFWwindow* win = init_context();

    /* Program + VBO/EBO/attrib */
    GLuint prog = makeProgram(VS_SRC, FS_SRC);
    GLint aPos   = glGetAttribLocation(prog,"aPos");
    GLint uColor = glGetUniformLocation(prog,"uColor");
    if(aPos<0 || uColor<0) die("attrib/uniform not found");

    GLuint vbo=0, ebo=0;
    glGenBuffers(1,&vbo); glBindBuffer(GL_ARRAY_BUFFER,vbo);
    glBufferData(GL_ARRAY_BUFFER,sizeof(QUAD),QUAD,GL_STATIC_DRAW);
    glGenBuffers(1,&ebo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,sizeof(IDX),IDX,GL_STATIC_DRAW);
    glEnableVertexAttribArray(aPos);
    glVertexAttribPointer(aPos,2,GL_FLOAT,GL_FALSE,2*sizeof(GLfloat),(void*)0);

    /* FBO hazırla */
    GLuint fbo=0, rbo=0;
    make_fbo(&fbo,&rbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);

    /* ---------- TC-5 / HLR-4: Blend KAPALI iken glBlendColor etkisiz olmalı ---------- */
    unsigned char refBuf[W*H*4], tstBuf[W*H*4];

    /* Ön koşul: GL_BLEND devre dışı */
    glDisable(GL_BLEND);

    /* Referans: glBlendColor ÇAĞIRMADAN çiz (örn. opak YEŞİL) */
    draw_color(prog, aPos, uColor, 0.0f, 1.0f, 0.0f, 1.0f);
    read_frame(refBuf);

    /* Test: glBlendColor(1,0,0,1) çağır → blend HALA kapalı → aynı sahneyi çiz */
    glBlendColor(1.0f,0.0f,0.0f,1.0f);
    draw_color(prog, aPos, uColor, 0.0f, 1.0f, 0.0f, 1.0f);
    read_frame(tstBuf);

    /* Bit düzeyinde karşılaştırma */
    int same = (memcmp(refBuf, tstBuf, sizeof(refBuf)) == 0);
    if(same){
        printf("TC-5 / HLR-4: PASS — GL_BLEND kapaliyken glBlendColor hicbir goruntu degisikligi yaratmadi (bit-esit).\n");
    }else{
        printf("TC-5 / HLR-4: FAIL — GL_BLEND kapaliyken goruntu degisti (beklenmiyor).\n");
    }

    /* ---------- (Ek) HLR-5 kontrolu: S=CONST_COLOR, D=1-S ---------- */
    /* Fikir: hedefi siyah yap, kaynagi beyaz ciz → sonucun sabit renge ~ esit olmasi gerekir */
    glEnable(GL_BLEND);
    glBlendFunc(GL_CONSTANT_COLOR, GL_ONE_MINUS_CONSTANT_COLOR);

    const GLfloat KR=0.25f, KG=0.50f, KB=0.75f, KA=1.0f;
    glBlendColor(KR,KG,KB,KA);

    /* Hedef = siyah */
    glViewport(0,0,W,H);
    glClearColor(0,0,0,1);
    glClear(GL_COLOR_BUFFER_BIT);

    /* Kaynak = beyaz (1,1,1,1) */
    draw_color(prog, aPos, uColor, 1.0f,1.0f,1.0f,1.0f);

    /* Merkez pikseli oku ve K'ya yakın mı bak */
    unsigned char p[4]={0};
    glReadPixels(W/2, H/2, 1,1, GL_RGBA, GL_UNSIGNED_BYTE, p);
    float r=p[0]/255.f, g=p[1]/255.f, b=p[2]/255.f, a=p[3]/255.f;

    const float eps=0.06f; /* RGBA4 + yuvarlama için küçük tolerans */
    int ok_hlr5 = approx(r,KR,eps) && approx(g,KG,eps) && approx(b,KB,eps);
    if(ok_hlr5){
        printf("HLR-5: PASS — S=CONST_COLOR ve D=1-S ile sonuc ~ K (S+D=1 mantigi dogrulandi).\n");
    }else{
        printf("HLR-5: WARN — Beklenen (%.2f,%.2f,%.2f), okunan (%.2f,%.2f,%.2f)\n", KR,KG,KB, r,g,b);
    }

    /* Temizlik (geliştirme ortamı; SC’de silmeyebilirsin) */
    glDeleteFramebuffers(1,&fbo);
    glDeleteRenderbuffers(1,&rbo);
    glDeleteBuffers(1,&vbo);
    glDeleteBuffers(1,&ebo);
    glDeleteProgram(prog);

    glfwDestroyWindow(win);
    glfwTerminate();
    return 0;
}