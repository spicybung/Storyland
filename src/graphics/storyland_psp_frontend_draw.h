#pragma once

#include "src/graphics/storyland_frontend_widgets.h"
#include "src/leeds/leeds_frontend.h"
#include "src/leeds/storyland_frontend_settings.h"
#include "src/storyland/storyland_radio_stations.h"

struct StorylandPspFrontendDrawServices {
    const StorylandRetailHudAssets* artwork = nullptr;
    std::function<std::string(const std::string&)> translate;
    std::function<int(const StorylandFrontendElement&)> value;
    std::function<bool(const StorylandFrontendElement&)> enabled;
    std::function<std::string(const StorylandFrontendElement&)> caption;
    std::function<void(const StorylandFrontendElement&,ImVec2,ImVec2)> custom;
    std::function<void(ImVec2,ImVec2,bool)> map;
    std::string status;
};

struct StorylandPspFrontendPress {
    std::string element, event;
    bool master = false;
};

inline const char* storylandPspFooterEvent(const std::string& texture) {
    if(texture=="btn_circle_psp")return "TRIGGER_CANCEL_PRESSED";
    if(texture=="btn_cross_psp")return "TRIGGER_OK_PRESSED";
    if(texture=="btn_square_psp")return "TRIGGER_SQUARE_PRESSED";
    if(texture=="btn_up_psp")return "TRIGGER_UP_PRESSED";
    if(texture=="btn_down_psp")return "TRIGGER_DOWN_PRESSED";
    if(texture=="btn_left_psp")return "TRIGGER_LEFT_PRESSED";
    if(texture=="btn_right_psp")return "TRIGGER_RIGHT_PRESSED";
    return nullptr;
}

inline void storylandDrawPspRadioIcons(const StorylandRetailHudAssets* artwork,int selectedStation,
        ImVec2 first,ImVec2 last) {
    const int columns=5,rows=2;
    const float size=std::min((last.x-first.x)/columns,(last.y-first.y)/rows);
    if(size<=0)return;
    auto* draw=ImGui::GetBackgroundDrawList();
    for(int station=0;station<9;++station) {
        const char* key=storylandRadioChannelKey(station,true);
        const std::string role=std::string("radio:")+key;
        auto icon=storylandRetailSpriteTexture(artwork,"retail:"+role);
        if(!icon)icon=storylandRetailSpriteTexture(artwork,role);
        if(!icon)continue;
        const ImVec2 pos(first.x+(station%columns)*(last.x-first.x)/columns,first.y+(station/columns)*size);
        draw->AddImage(icon,pos,ImVec2(pos.x+size,pos.y+size),ImVec2(0,0),ImVec2(1,1),
            station==selectedStation?IM_COL32_WHITE:IM_COL32(128,128,128,255));
    }
}

inline StorylandPspFrontendPress storylandDrawPspFrontend(const StorylandFrontend& frontend,
        const StorylandPspFrontendDrawServices& services, ImVec2 first, ImVec2 last, bool pointerEnabled) {
    StorylandPspFrontendPress press;
    const auto master=frontend.pages.find("MASTER");
    if(master==frontend.pages.end())return press;
    const float width=master->second.width,height=master->second.height;
    const float scale=std::min((last.x-first.x)/width,(last.y-first.y)/height);
    if(scale<=0)return press;
    const ImVec2 origin((first.x+last.x-width*scale)*.5f,(first.y+last.y-height*scale)*.5f);
    const auto point=[&](float x,float y) {return ImVec2(origin.x+x*scale,origin.y+y*scale);};
    auto* draw=ImGui::GetBackgroundDrawList();
    draw->AddRectFilled(first,last,IM_COL32_BLACK);
    draw->PushClipRect(origin,point(width,height),true);
    const auto translate=[&](const std::string& key) {
        if(const char* label=storylandVcsMainMenuLabel(key))return std::string(label);
        return services.translate?services.translate(key):key;
    };
    const auto text=[&](const StorylandFrontendElement& e,const std::string& caption,
            float x,float y,float available,int alignment,ImU32 color,bool fit=false) {
        if(caption.empty())return;
        static constexpr const char* fonts[]={"fancytext","gametext","bigtext","pagertext"};
        const char* font=storylandRetailFrontendFont(services.artwork,fonts[std::clamp(e.font,0,3)]);
        float lineHeight=32;
        if(services.artwork) {
            const auto it=services.artwork->fonts.find(font);
            if(it!=services.artwork->fonts.end())lineHeight=float(it->second.height);
        }
        StorylandTextLayout layout;
        layout.horizontalScale=e.scaleX/std::max(.01f,e.scaleY);
        if(fit&&available>0) {
            const float measured=storylandMeasurePlayTestText(services.artwork,caption.c_str(),
                lineHeight*e.scaleY*scale,0,font,&layout).x;
            if(measured>available*scale)layout.horizontalScale*=available*scale/measured;
        }
        layout.rightAligned=alignment==2;
        const float pixelHeight=lineHeight*e.scaleY*scale;
        const float pixelWidth=available*scale;
        if(pixelWidth>0) {
            const auto measured=storylandMeasurePlayTestText(services.artwork,caption.c_str(),pixelHeight,0,font,&layout);
            if(measured.x>pixelWidth)layout.horizontalScale*=pixelWidth/measured.x;
        }
        storylandDrawPlayTestText(draw,services.artwork,point(x,y),color,caption.c_str(),
            pixelHeight,0,font,alignment==1,&layout);
    };
    enum class Layer { Background, Active, Tabs, Footer };
    const bool clicked=pointerEnabled&&ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    const auto render=[&](const StorylandFrontendPage& page,Layer layer) {
        for(const auto& e:page.elements) {
            const bool backdrop=e.type=="IMAGE_MENU_ITEM"&&e.name=="Background";
            if((layer==Layer::Background&&!backdrop)||(layer==Layer::Tabs&&backdrop))continue;
            const bool enabled=!services.enabled||services.enabled(e);
            const bool highlighted=enabled&&((layer==Layer::Tabs&&frontend.masterHighlight==e.name)||
                (layer==Layer::Active&&!frontend.masterFocus&&frontend.highlighted==e.name));
            const ImU32 color=enabled?(highlighted?e.highlightColor:e.color):IM_COL32(110,110,110,255);
            const ImVec2 min=point(e.x,e.y),max=point(e.x+e.width,e.y+e.height);
            if(e.type=="IMAGE_MENU_ITEM") {
                std::string name=e.texture;
                std::transform(name.begin(),name.end(),name.begin(),[](unsigned char c){return char(std::tolower(c));});
                auto texture=storylandRetailSpriteTexture(services.artwork,"retail:"+name);
                if(!texture)texture=storylandRetailSpriteTexture(services.artwork,name);
                if(!texture)texture=storylandRetailSpriteTexture(services.artwork,"frontend:"+name);
                if(texture)draw->AddImage(texture,min,max);
                if(layer==Layer::Footer&&clicked&&ImGui::IsMouseHoveringRect(min,max,false))
                    if(const char* event=storylandPspFooterEvent(name))press={{},event,false};
                continue;
            }
            const int value=services.value?services.value(e):0;
            std::string caption=services.caption?services.caption(e):std::string{};
            if(page.name=="MP_ERROR_PAGE"&&e.name=="ErrorMsg")
                caption="PSP ad hoc multiplayer is unavailable.";
            if(caption.empty()&&!e.states.empty())
                caption=translate(e.states[size_t(std::clamp(value,0,int(e.states.size())-1))]);
            const float anchor=e.x+(e.horizontal==1?e.width*.5f:e.horizontal==2?e.width:0);
            float captionWidth=e.width;
            if(layer==Layer::Tabs) {
                for(const auto& peer:page.elements)
                    if(peer.y==e.y&&peer.x>e.x)captionWidth=std::min(captionWidth,peer.x-e.x);
                captionWidth=std::max(1.0f,captionWidth-3);
            }
            if(e.label.empty()||e.states.size()!=1||e.label!=e.states.front())
                text(e,caption,anchor,e.y,captionWidth,e.horizontal,color);
            if(!e.label.empty()&&e.type!="SCROLLING_ITEM"&&e.type!="CONTROL_PAD_ITEM")text(e,translate(e.label),e.x+e.labelX,e.y+e.labelY,0,
                e.labelAlignment==1?2:0,color);
            if(e.type=="SLIDER_MENU_ITEM") {
                const int range=std::max(1,e.maximum-e.minimum);
                const int segments=std::clamp((range+e.step-1)/e.step,1,128);
                for(int i=0;i<segments;++i) {
                    const float x=e.x+e.width*i/segments;
                    const float h=4+8.0f*(i+1)/segments;
                    draw->AddRectFilled(point(x,e.y+12-h),point(x+e.width/segments-2,e.y+12),
                        i*range<(value-e.minimum)*segments?color:IM_COL32(70,70,70,255));
                }
            }
            if(e.type=="CONTROL_PAD_ITEM"&&!e.padLayouts.empty()) {
                const auto controlValue=[&](const char* hook) {
                    if(!services.value)return 0;
                    for(const auto& setting:page.elements)
                        if(setting.hook==hook)return services.value(setting)!=0?1:0;
                    return 0;
                };
                const int layoutIndex=(controlValue("HOOK_PAD_VIEW_ONFOOT")?0:4)+
                    2*controlValue("HOOK_PAD_SETUP")+controlValue("HOOK_PAD_SWAP_ANALOGUE_AND_DPAD");
                if(size_t(layoutIndex)<e.padLayouts.size()) {
                    const auto& layout=e.padLayouts[size_t(layoutIndex)];
                    const auto addSprite=[&](const std::string& name,float x,float y,float w,float h) {
                        auto image=storylandRetailSpriteTexture(services.artwork,"retail:"+name);
                        if(!image)image=storylandRetailSpriteTexture(services.artwork,name);
                        if(image)draw->AddImage(image,point(e.x+x,e.y+y),point(e.x+x+w,e.y+y+h));
                    };
                    addSprite(e.texture,0,0,e.width,e.height);
                    for(const auto* arrow:{&layout.arrows,&e.padRightArrows})
                        addSprite(arrow->texture,arrow->x,arrow->y,arrow->width,arrow->height);
                    for(const auto& label:layout.labels) {
                        const float x=e.x+label.x+(label.leftSide?0:e.width);
                        const float available=std::max(1.0f,(label.leftSide?x:width-x)-4.0f);
                        text(e,translate(label.key),x,e.y+label.y,available,label.leftSide?2:0,color,true);
                    }
                }
            }
            if(e.custom=="CUSTOM_ITEM_RADIO_ICONS") {
                int station=0;
                if(services.value)for(const auto& setting:page.elements)
                    if(setting.hook=="HOOK_RADIO_STATION"){station=services.value(setting);break;}
                storylandDrawPspRadioIcons(services.artwork,station,min,max);
            }
            if(e.custom=="CUSTOM_ITEM_MAP"&&services.map)
                services.map(min,max,!frontend.masterFocus&&pointerEnabled);
            if(services.custom&&(e.type=="CUSTOM_ITEM"||e.type=="SCROLLING_ITEM"))
                services.custom(e,min,max);
            if(!clicked||!enabled||e.triggers.empty()||(layer!=Layer::Tabs&&layer!=Layer::Active))continue;
            if(layer==Layer::Active&&frontend.masterFocus)continue;
            const float hitLeft=e.label.empty()?e.x:std::min(e.labelAlignment==1?0.0f:e.x+e.labelX,e.x);
            if(!ImGui::IsMouseHoveringRect(point(hitLeft,e.y),point(e.x+e.width,e.y+std::min(22.0f,e.height)),false))
                continue;
            const char* event="TRIGGER_OK_PRESSED";
            if(!e.triggers.count(event)&&e.triggers.count("TRIGGER_RIGHT_PRESSED"))
                event=ImGui::GetIO().MousePos.x<min.x+(max.x-min.x)*.5f?"TRIGGER_LEFT_PRESSED":"TRIGGER_RIGHT_PRESSED";
            press={e.name,event,layer==Layer::Tabs};
        }
    };
    render(master->second,Layer::Background);
    const auto active=frontend.pages.find(frontend.activePage);
    if(active!=frontend.pages.end())render(active->second,Layer::Active);
    if(frontend.masterFocus)render(master->second,Layer::Tabs);
    const auto footer=frontend.pages.find("BUTTONS"+std::to_string(frontend.buttonConfig));
    if(footer!=frontend.pages.end())render(footer->second,Layer::Footer);
    const auto& error=frontend.error.empty()?services.status:frontend.error;
    if(!error.empty()) {
        StorylandFrontendElement note;
        note.scaleX=.35f;note.scaleY=.45f;
        text(note,error,18,205,width-36,0,IM_COL32(255,188,152,255));
    }
    draw->PopClipRect();
    return press;
}
