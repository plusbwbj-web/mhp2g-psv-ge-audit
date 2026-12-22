#include <vita2d.h>
#include <psp2/gxm.h>
#include <psp2/shacccg.h>
#include <psp2/sysmodule.h>
#include <stdio.h>
#include <string.h>

// Runtime Cg compile + custom GXM draw inside the vita2d context. No game,
// no save, no input. Screen should become red if the custom shader path works.
static const char *kVs =
    "float4 main(float4 position : POSITION) : POSITION {\n"
    "  return position;\n"
    "}\n";
static const char *kFs =
    "float4 main() : COLOR {\n"
    "  return float4(1.0, 0.0, 0.0, 1.0);\n"
    "}\n";

static SceShaccCgSourceFile source;
static SceShaccCgSourceFile *open_file(const char *n,
        const SceShaccCgSourceLocation *l, const SceShaccCgCompileOptions *o,
        const char **e) {
    (void)n; (void)l; (void)o; (void)e;
    return &source;
}
static void release_file(const SceShaccCgSourceFile *f,
        const SceShaccCgCompileOptions *o) {
    (void)f; (void)o;
}
static const SceShaccCgCompileOutput *compile(FILE *log, const char *label,
        const char *text, SceShaccCgTargetProfile profile) {
    source.fileName = "shader.cg";
    source.text = text;
    source.size = (SceUInt32)strlen(text);
    SceShaccCgCallbackList callbacks;
    memset(&callbacks, 0, sizeof(callbacks));
    sceShaccCgInitializeCallbackList(&callbacks, SCE_SHACCCG_TRIVIAL);
    callbacks.openFile = open_file;
    callbacks.releaseFile = release_file;
    SceShaccCgCompileOptions options;
    memset(&options, 0, sizeof(options));
    sceShaccCgInitializeCompileOptions(&options);
    options.mainSourceFile = "shader.cg";
    options.entryFunctionName = "main";
    options.targetProfile = profile;
    const SceShaccCgCompileOutput *out =
        sceShaccCgCompileProgram(&options, &callbacks, 0);
    if (!out) {
        fprintf(log, "%s compile: null\n", label);
        return NULL;
    }
    fprintf(log, "%s compile: size=%u diagnostics=%d\n", label,
        out->programSize, out->diagnosticCount);
    for (int i = 0; i < out->diagnosticCount; ++i) {
        const SceShaccCgDiagnosticMessage *d = &out->diagnostics[i];
        fprintf(log, "  diag[%d] level=%d code=%u %s\n", i, (int)d->level,
            (unsigned)d->code, d->message ? d->message : "(null)");
    }
    if (out->programSize == 0) {
        sceShaccCgDestroyCompileOutput(out);
        return NULL;
    }
    return out;
}

int main(void) {
    FILE *log = fopen("ux0:data/BridgeCheck/shaccgxm.log", "w");
    if (!log) return 2;
    setvbuf(log, NULL, _IONBF, 0);
    fprintf(log, "start\n"); fflush(log);
    int rc = sceSysmoduleLoadModule(SCE_SYSMODULE_SHACCCG);
    fprintf(log, "module rc=%d\n", rc); fflush(log);
    const char *ver = sceShaccCgGetVersionString();
    fprintf(log, "version=%s\n", ver); fflush(log);
    if (vita2d_init() < 0) {
        fprintf(log, "vita2d_init failed\n");
        fclose(log);
        return 3;
    }
    SceGxmContext *ctx = vita2d_get_context();
    SceGxmShaderPatcher *patcher = vita2d_get_shader_patcher();
    if (!ctx || !patcher) {
        fprintf(log, "context/patcher null\n");
        vita2d_fini();
        fclose(log);
        return 4;
    }
    const SceShaccCgCompileOutput *vout =
        compile(log, "vertex", kVs, SCE_SHACCCG_PROFILE_VP);
    const SceShaccCgCompileOutput *fout =
        compile(log, "fragment", kFs, SCE_SHACCCG_PROFILE_FP);
    if (!vout || !fout) {
        fprintf(log, "compile failed\n");
        vita2d_fini();
        fclose(log);
        return 5;
    }
    SceGxmShaderPatcherId vid = 0, fid = 0;
    int e1 = sceGxmShaderPatcherRegisterProgram(patcher,
        (const SceGxmProgram *)vout->programData, &vid);
    int e2 = sceGxmShaderPatcherRegisterProgram(patcher,
        (const SceGxmProgram *)fout->programData, &fid);
    fprintf(log, "register v=%d f=%d\n", e1, e2);
    if (e1 || e2) {
        vita2d_fini();
        fclose(log);
        return 6;
    }
    const SceGxmProgram *vpProg = sceGxmShaderPatcherGetProgramFromId(vid);
    const SceGxmProgramParameter *pos =
        sceGxmProgramFindParameterByName(vpProg, "position");
    if (!pos) {
        fprintf(log, "position parameter missing\n");
        vita2d_fini();
        fclose(log);
        return 7;
    }
    SceGxmVertexAttribute attr;
    memset(&attr, 0, sizeof(attr));
    attr.streamIndex = 0;
    attr.offset = 0;
    attr.format = SCE_GXM_ATTRIBUTE_FORMAT_F32;
    attr.componentCount = 4;
    attr.regIndex = (uint16_t)sceGxmProgramParameterGetIndex(vpProg, pos);
    SceGxmVertexStream stream;
    memset(&stream, 0, sizeof(stream));
    stream.stride = 16;
    stream.indexSource = SCE_GXM_INDEX_SOURCE_INDEX_16BIT;
    SceGxmVertexProgram *vp = NULL;
    int e3 = sceGxmShaderPatcherCreateVertexProgram(patcher, vid, &attr, 1,
        &stream, 1, &vp);
    SceGxmBlendInfo blend;
    memset(&blend, 0, sizeof(blend));
    blend.colorMask = SCE_GXM_COLOR_MASK_ALL;
    blend.colorFunc = SCE_GXM_BLEND_FUNC_NONE;
    blend.alphaFunc = SCE_GXM_BLEND_FUNC_NONE;
    blend.colorSrc = SCE_GXM_BLEND_FACTOR_ONE;
    blend.colorDst = SCE_GXM_BLEND_FACTOR_ZERO;
    blend.alphaSrc = SCE_GXM_BLEND_FACTOR_ONE;
    blend.alphaDst = SCE_GXM_BLEND_FACTOR_ZERO;
    SceGxmFragmentProgram *fp = NULL;
    int e4 = sceGxmShaderPatcherCreateFragmentProgram(patcher, fid,
        SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4, SCE_GXM_MULTISAMPLE_NONE,
        &blend, vpProg, &fp);
    fprintf(log, "programs v=%d f=%d vp=%p fp=%p reg=%u\n", e3, e4,
        (void *)vp, (void *)fp, (unsigned)attr.regIndex);
    if (e3 || e4 || !vp || !fp) {
        vita2d_fini();
        fclose(log);
        return 8;
    }
    static float vertices[3][4] = {
        {-1.0f, -1.0f, 0.0f, 1.0f},
        { 3.0f, -1.0f, 0.0f, 1.0f},
        {-1.0f,  3.0f, 0.0f, 1.0f},
    };
    static uint16_t indices[3] = {0, 1, 2};
    vita2d_start_drawing();
    vita2d_clear_screen();
    sceGxmSetVertexProgram(ctx, vp);
    sceGxmSetFragmentProgram(ctx, fp);
    sceGxmSetVertexStream(ctx, 0, vertices);
    int e5 = sceGxmDraw(ctx, SCE_GXM_PRIMITIVE_TRIANGLES,
        SCE_GXM_INDEX_FORMAT_U16, indices, 3);
    fprintf(log, "draw=%d\n", e5);
    vita2d_end_drawing();
    vita2d_swap_buffers();
    sceShaccCgDestroyCompileOutput(vout);
    sceShaccCgDestroyCompileOutput(fout);
    sceShaccCgReleaseCompiler();
    vita2d_fini();
    int bad = rc || e5;
    fprintf(log, "shaccgxm end bad=%d\n", bad);
    fclose(log);
    return bad;
}
