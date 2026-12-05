#pragma once

#include <string>

inline std::string storylandPlainModelTestIssue(const std::string& original, const std::string& location) {
    const auto has = [&](const char* text) { return original.find(text) != std::string::npos; };
    if (has("Companion archive ") && has("is not a native ")) {
        if (has("native PSP")) return "The texture file is not in PSP format. Export the textures as PSP and open the model again.";
        if (has("native PS2")) return "The texture file is not in PS2 format. Export the textures as PS2 and open the model again.";
    }
    if (has("for the other console"))
        return "The model and texture file are for different consoles. Export both for the same console.";
    if (has("Unbound material textures: ")) {
        const auto end = original.find(". No ");
        return "Missing textures: " + original.substr(27, end == std::string::npos ? end : end - 27) +
            ". Check the matching CHK or XTX file.";
    }
    if (has("Cannot read companion texture archive") || has("Cannot decode companion texture archive"))
        return "The matching texture file could not be opened or read.";
    if (has("Invalid companion texture archive") || has("matching texture archive contains invalid data"))
        return "The matching texture file contains invalid data.";
    if (has("RslSkin.numUsedBones")) {
        const auto found = original.find("; found ");
        return "The number of bones in use does not match the total bone count." +
            (found == std::string::npos ? std::string() : " Found " + original.substr(found + 8));
    }
    if (has("hardware bone palette slot") || has("strip-palette indices"))
        return "The model refers to a bone that does not exist. Check the exported skeleton and skin weights.";
    if (has("wrong matrix ordinal")) return "Some vertices are linked to the wrong bones in the preview.";
    if (has("preview influence count differs")) return "The preview does not preserve all of the model's skin weights.";
    if (has("no unique hierarchy node")) return "Some skin weights cannot be matched to a single bone.";
    if (has("raw skin weights that do not sum to 128"))
        return "Skin weights do not add up to 100% on " + original.substr(0, original.find(" source vertices")) + " vertices.";
    if (has("No supported PSP geometry or PS2 DMA/VIF/GIF"))
        return "The model's geometry format could not be checked.";
    if (has("DMA tags were found, but no VIF")) return "Part of the PS2 graphics data could not be read.";
    if (has("VIF DIRECT/DIRECTHL")) return "A PS2 graphics transfer contains no recognizable drawing commands.";
    if (has("source-byte validator") || has("not fully checked") || has("not fully supported"))
        return "Some model data uses a format that Storyland cannot fully check yet.";
    if (has("FrameList/HAnim skeleton")) return "The character's skeleton could not be read.";
    if (has("Skin PLG bone weights")) return "The character's skin weights could not be read.";
    if (has("RenderWare chunk graph validation failed")) return "The DFF file structure could not be read.";
    if (has("relocation") || has("Relocation") || has("Relocated") || has("runtime pointer") || has("file-relative pointer")) {
        if (has("missing") || has("will not be relocated")) return "A link needed to load the model is missing from the file's address table.";
        if (has("duplicate") || has("Duplicate")) return "The file's address table lists the same link more than once.";
        if (has("runtime address")) return "A model data link cannot be checked from this file alone.";
        if (has("outside") || has("invalid")) return "A model data link points to an invalid location.";
        return "The file's address table needs attention. See Technical report for the exact location.";
    }
    if (location.rfind("Model |", 0) != 0 && location.rfind("PSP |", 0) != 0 && !location.empty()) {
        if (has("missing from this file") || has("missing program") || has("unavailable"))
            return "A PS2 graphics command needs data that is not available in this file.";
        if (has("Unsupported") || has("unsupported") || has("could not be checked") || has("incomplete"))
            return "Storyland cannot fully check this PS2 graphics command yet.";
        return "There is a problem in the PS2 graphics data. See Technical report for the command and location.";
    }
    std::string text = original;
    const auto replace = [&](const char* before, const char* after) {
        const std::string from(before), to(after);
        size_t pos = 0;
        while ((pos = text.find(from, pos)) != std::string::npos) {
            text.replace(pos, from.size(), to);
            pos += to.size();
        }
    };
    replace("non-finite", "invalid numerical");
    replace("degenerate triangles", "triangles with repeated vertices");
    replace("vertex array", "vertex list");
    replace("source vertices", "stored vertices");
    replace("source vertex", "stored vertex");
    replace("decoded", "read");
    replace("material descriptor", "material");
    replace("runtime part", "model part");
    replace("PS2 PED", "PS2 character");
    replace("inverse-bind matrix array", "rest-pose bone matrices");
    replace("Inverse-bind matrix", "Rest-pose bone matrix");
    replace("Inverse-bind matrices", "Rest-pose bone matrices");
    replace("inverse-bind", "rest-pose");
    replace("skin influences", "bone weights");
    replace("skin influence", "bone weight");
    replace("out-of-range parent index", "parent bone that does not exist");
    replace("contain a cycle", "form a loop");
    replace("hierarchy node", "bone");
    replace("Atomic", "mesh part");
    replace("Clump", "model group");
    replace("pointer", "file link");
    replace("UV products", "scaled texture coordinates");
    replace("UVs", "texture coordinates");
    replace("LOD/UV scale", "texture scale");
    replace("VTYPE", "vertex format");
    replace("stride", "vertex record size");
    replace("raster", "image");
    replace("truncated", "cut short");
    replace("is null", "is missing");
    replace("Native PED warning:", "Character model:");
    return text;
}
