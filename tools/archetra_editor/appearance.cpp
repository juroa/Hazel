#include "panels.hpp"

#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dwrite.h>
#include <wrl/client.h>

#include <climits>
#endif

namespace editor {
namespace {

#ifdef _WIN32
using Microsoft::WRL::ComPtr;

// DirectWrite resolves both the installed file and the face within a collection.
ImFont* load_face(IDWriteFontCollection& fonts, const wchar_t* name, DWRITE_FONT_WEIGHT weight,
                  ImFont* merge_into = nullptr)
{
    UINT32 index{};
    BOOL found{};
    ComPtr<IDWriteFontFamily> family;
    ComPtr<IDWriteFont> font;
    ComPtr<IDWriteFontFace> face;
    if (FAILED(fonts.FindFamilyName(name, &index, &found)) || !found ||
        FAILED(fonts.GetFontFamily(index, &family)) ||
        FAILED(family->GetFirstMatchingFont(weight, DWRITE_FONT_STRETCH_NORMAL,
                                           DWRITE_FONT_STYLE_NORMAL, &font)) ||
        FAILED(font->CreateFontFace(&face)) ||
        (face->GetType() != DWRITE_FONT_FACE_TYPE_TRUETYPE &&
         face->GetType() != DWRITE_FONT_FACE_TYPE_OPENTYPE_COLLECTION))
        return nullptr;

    UINT32 count = 1, key_size{};
    const void* key{};
    UINT64 size{};
    ComPtr<IDWriteFontFile> file;
    ComPtr<IDWriteFontFileLoader> loader;
    ComPtr<IDWriteFontFileStream> stream;
    if (FAILED(face->GetFiles(&count, &file)) || count != 1 ||
        FAILED(file->GetReferenceKey(&key, &key_size)) || FAILED(file->GetLoader(&loader)) ||
        FAILED(loader->CreateStreamFromKey(key, key_size, &stream)) ||
        FAILED(stream->GetFileSize(&size)) || !size || size > INT_MAX)
        return nullptr;

    const void* data{};
    void* fragment{};
    if (FAILED(stream->ReadFileFragment(&data, 0, size, &fragment)))
        return nullptr;
    // The atlas copies borrowed bytes before returning.
    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = false;
    cfg.FontNo = face->GetIndex();
    cfg.MergeMode = merge_into != nullptr;
    cfg.DstFont = merge_into;
    auto* result = ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<void*>(data),
                                                             int(size), 20, &cfg);
    stream->ReleaseFileFragment(fragment);
    return result;
}
#endif

ImVec4 rgb(unsigned value)
{
    return {float(value >> 16) / 255, float((value >> 8) & 255) / 255, float(value & 255) / 255, 1};
}

} // namespace

void Appearance::load_fonts()
{
#ifdef _WIN32
    ComPtr<IDWriteFactory> factory;
    ComPtr<IDWriteFontCollection> fonts;
    if (SUCCEEDED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                      reinterpret_cast<IUnknown**>(factory.GetAddressOf()))) &&
        SUCCEEDED(factory->GetSystemFontCollection(&fonts))) {
        const auto latin = [&](DWRITE_FONT_WEIGHT weight) {
            auto* face = load_face(*fonts.Get(), L"Segoe UI", weight);
            if (face)
                load_face(*fonts.Get(), L"Microsoft YaHei", weight, face);
            return face;
        };
        segoe.regular = latin(DWRITE_FONT_WEIGHT_NORMAL);
        if (segoe.regular)
            segoe.strong = latin(DWRITE_FONT_WEIGHT_SEMI_BOLD);
        yahei.regular = load_face(*fonts.Get(), L"Microsoft YaHei", DWRITE_FONT_WEIGHT_NORMAL);
        if (yahei.regular)
            yahei.strong = load_face(*fonts.Get(), L"Microsoft YaHei", DWRITE_FONT_WEIGHT_BOLD);
    }
#endif
    chinese = !segoe.regular && yahei.regular;
    builtin = !face().regular;
    if (builtin)
        segoe.regular = ImGui::GetIO().Fonts->AddFontDefault();
    if (!segoe.strong)
        segoe.strong = segoe.regular;
    if (!yahei.strong)
        yahei.strong = yahei.regular;
}

void Appearance::apply() const
{
    ImGui::GetIO().FontDefault = face().regular;
    auto& style = ImGui::GetStyle();
    style.FontSizeBase = float(size);
    style.WindowPadding = {10, 9};
    style.FramePadding = {10, 5};
    style.ItemSpacing = {5, 5};
    style.ItemInnerSpacing = {6, 5};
    style.WindowMinSize = {1, 1};
    style.ScrollbarSize = 10;
    style.ScrollbarRounding = style.GrabRounding = 0;
    const auto color = [this](unsigned light, unsigned night) { return rgb(dark ? night : light); };
    auto& c = style.Colors;
    c[ImGuiCol_Text] = color(0x19334A, 0xECF0F5);
    c[ImGuiCol_TextDisabled] = color(0x536C83, 0xB0C0CF);
    c[ImGuiCol_WindowBg] = c[ImGuiCol_PopupBg] = color(0xFFFFFF, 0x303338);
    c[ImGuiCol_ChildBg] = color(0xF5F8FC, 0x2B2E33);
    c[ImGuiCol_Border] = c[ImGuiCol_Separator] = color(0xCDDCEC, 0x4A4F57);
    c[ImGuiCol_FrameBg] = color(0xE9F1FC, 0x25292F);
    c[ImGuiCol_FrameBgHovered] = color(0xD9EAF8, 0x414D5A);
    c[ImGuiCol_FrameBgActive] = color(0xC9F4F8, 0x4B627E);
    c[ImGuiCol_Button] = color(0xD7F4F9, 0x415C73);
    c[ImGuiCol_ButtonHovered] = color(0x9CF0F5, 0x537B9C);
    c[ImGuiCol_ButtonActive] = color(0x73DEE9, 0x397B97);
    c[ImGuiCol_Header] = c[ImGuiCol_TextSelectedBg] = color(0x9CF0F5, 0x39698F);
    c[ImGuiCol_HeaderHovered] = color(0xD9F7FC, 0x3C4F62);
    c[ImGuiCol_HeaderActive] = color(0x7FE6EF, 0x4679A5);
    c[ImGuiCol_CheckMark] = color(0x056B78, 0x8CE5FA);
    c[ImGuiCol_ScrollbarBg] = c[ImGuiCol_WindowBg];
    c[ImGuiCol_ScrollbarGrab] = color(0xB0C5DF, 0x606C79);
    c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgActive] = color(0xD9E3F2, 0x24282D);
    c[ImGuiCol_ModalWindowDimBg] = {0.07f, 0.15f, 0.24f, 0.32f};
}

} // namespace editor
