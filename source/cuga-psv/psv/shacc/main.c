#include <psp2/shacccg.h>
#include <psp2/sysmodule.h>
#include <stdio.h>
#include <string.h>

// Minimal read-only test: compile two custom Cg shaders at runtime with the
// PSV system SceShaccCg compiler (libshacccg.suprx). No game, no save, no input.
static const char *kVertex =
    "float4 main(float4 position : POSITION) : POSITION {\n"
    "  return position;\n"
    "}\n";
static const char *kFragment =
    "float4 main() : COLOR {\n"
    "  return float4(1.0, 0.0, 0.0, 1.0);\n"
    "}\n";

static SceShaccCgSourceFile source;
static SceShaccCgSourceFile *open_file(const char *name,
        const SceShaccCgSourceLocation *from, const SceShaccCgCompileOptions *o,
        const char **error) {
    (void)name; (void)from; (void)o; (void)error;
    return &source;
}
static void release_file(const SceShaccCgSourceFile *file,
        const SceShaccCgCompileOptions *o) {
    (void)file; (void)o;
}

static int compile(FILE *f, const char *label, const char *text,
        SceShaccCgTargetProfile profile) {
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
        fprintf(f, "%s compile: null output\n", label);
        return 1;
    }
    fprintf(f, "%s compile: size=%u diagnostics=%d\n", label,
        out->programSize, out->diagnosticCount);
    int bad = out->programSize == 0;
    for (int i = 0; i < out->diagnosticCount; ++i) {
        const SceShaccCgDiagnosticMessage *d = &out->diagnostics[i];
        fprintf(f, "  diag[%d] level=%d code=%u %s\n", i, (int)d->level,
            (unsigned)d->code, d->message ? d->message : "(null)");
        if (d->level == SCE_SHACCCG_DIAGNOSTIC_LEVEL_ERROR) bad = 1;
    }
    sceShaccCgDestroyCompileOutput(out);
    return bad;
}

int main(void) {
    FILE *f = fopen("ux0:data/BridgeCheck/shacc.log", "w");
    if (!f) return 2;
    setvbuf(f, NULL, _IONBF, 0);
    fprintf(f, "start\n"); fflush(f);
    int rc = sceSysmoduleLoadModule(SCE_SYSMODULE_SHACCCG);
    fprintf(f, "module rc=%d\n", rc); fflush(f);
    const char *ver = sceShaccCgGetVersionString();
    fprintf(f, "version=%s\n", ver); fflush(f);
    int bad = 0;
    bad |= compile(f, "vertex", kVertex, SCE_SHACCCG_PROFILE_VP);
    bad |= compile(f, "fragment", kFragment, SCE_SHACCCG_PROFILE_FP);
    sceShaccCgReleaseCompiler();
    fprintf(f, "shacccg end bad=%d\n", bad);
    return fclose(f) || rc || bad;
}
