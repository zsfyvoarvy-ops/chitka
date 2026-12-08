#define _CRT_SECURE_NO_WARNINGS

#include <algorithm>

#include "gui.h"
using namespace ImGui;

namespace {
    std::vector<std::string> g_popup_scope_stack;

    bool IsWindowDescendantOf( const ImGuiWindow* window, const ImGuiWindow* parent ) {
        for ( const ImGuiWindow* current = window; current != nullptr; current = current->ParentWindow ) {
            if ( current == parent )
                return true;
        }

        return false;
    }

    bool IsWindowInBeginStackOf( const ImGuiWindow* window, const ImGuiWindow* parent ) {
        for ( const ImGuiWindow* current = window; current != nullptr; current = current->ParentWindowInBeginStack ) {
            if ( current == parent )
                return true;
        }

        return false;
    }

    bool IsWindowPartOfPopupHierarchy( const ImGuiWindow* window, const ImGuiWindow* popup_window ) {
        if ( window == nullptr || popup_window == nullptr )
            return false;

        if ( window == popup_window )
            return true;

        if ( window->RootWindowPopupTree == popup_window->RootWindowPopupTree )
            return true;

        return IsWindowDescendantOf( window, popup_window ) || IsWindowInBeginStackOf( window, popup_window );
    }

    bool ShouldClosePopupWindow( const ImGuiWindow* popup_window, bool hovered_trigger, bool close_on_right_click = false ) {
        if ( popup_window == nullptr )
            return false;

        const bool clicked_outside = IsMouseClicked( 0 ) || ( close_on_right_click && IsMouseClicked( 1 ) );
        if ( !clicked_outside || hovered_trigger )
            return false;

        const ImGuiWindow* hovered_window = GImGui->HoveredWindow;
        if ( IsWindowPartOfPopupHierarchy( hovered_window, popup_window ) )
            return false;

        return !IsWindowHovered( );
    }

    std::string build_popup_window_name( const char* name ) {
        const std::string window_name = name ? name : "";
        if ( g_popup_scope_stack.empty( ) || window_name.empty( ) ) {
            return window_name;
        }

        return g_popup_scope_stack.back( ) + "::" + window_name;
    }

    bool is_scoped_window_hovered( const std::string& scope_name ) {
        if ( scope_name.empty( ) ) {
            return false;
        }

        const std::string scope_prefix = scope_name + "::";
        for ( auto hovered_window = GImGui->HoveredWindow; hovered_window != nullptr; hovered_window = hovered_window->ParentWindow ) {
            const std::string hovered_name = hovered_window->Name ? hovered_window->Name : "";
            if ( hovered_name == scope_name || hovered_name.rfind( scope_prefix, 0 ) == 0 ) {
                return true;
            }
        }

        return false;
    }

    struct popup_scope_guard {
        explicit popup_scope_guard( std::string scope_name ) {
            g_popup_scope_stack.push_back( std::move( scope_name ) );
        }

        ~popup_scope_guard( ) {
            g_popup_scope_stack.pop_back( );
        }
    };

    float popup_offset_y( float anim, float max_offset = 12.f ) {
        const float t = std::clamp( 1.f - anim, 0.f, 1.f );
        return SCALE( max_offset ) * t;
    }
}

bool ui::tabs_manager::tab( int num ) {
    auto label = tabs[num].label;
    auto icon = tabs[num].icon;

    auto window = GetCurrentWindow( );
    auto id = window->GetID( label );

    const float tab_w = ImMax( SCALE( 120 ), GetContentRegionAvail( ).x );
    const float tab_h = SCALE( 36 );
    ImVec2 p = window->DC.CursorPos;
    ImRect bb( p, p + ImVec2{ tab_w, tab_h } );

    ItemSize( bb );
    ItemAdd( bb, id );

    bool hovered, held;
    bool pressed = ButtonBehavior( bb, id, &hovered, &held );

    bool selected = num == next_tab;

    if ( pressed && !selected ) {
        content_anim_dest = 0.f;
        next_tab = num;
    }

    struct s {
        float anim = 0;
        float hover = 0;
        float selected = 0;
        ImColor bg_col = 0;
        ImColor text_col = 0;
    }; auto& obj = anim_obj( label, 4, s{ } );

    obj.anim = anim( obj.anim, 0.f, 1.f, hovered || selected );
    obj.selected = anim( obj.selected, 0.f, 1.f, selected );
    obj.hover = anim( obj.hover, 0.f, 1.f, hovered );
    obj.bg_col = col_anim(
        col_anim( ImColor( 0, 0, 0, 0 ), GetColorU32( ImGuiCol_FrameBg ), obj.hover ),
        GetColorU32( ImGuiCol_Scheme ),
        obj.selected
    );
    obj.text_col = col_anim(
        col_anim( GetColorU32( ImGuiCol_TextHovered ), GetColorU32( ImGuiCol_Text ), obj.hover ),
        GetColorU32( ImGuiCol_Text ),
        obj.selected
    );

    const float rounding = SCALE( 8 );
    if ( obj.selected > 0.02f ) {
        window->DrawList->AddRect(
            bb.Min - ImVec2{ SCALE( 1.5f ), SCALE( 1.5f ) },
            bb.Max + ImVec2{ SCALE( 1.5f ), SCALE( 1.5f ) },
            GetColorU32( ImGuiCol_Scheme, 0.25f * obj.selected ),
            rounding + SCALE( 1.5f ),
            0,
            SCALE( 2.f )
        );
    }
    window->DrawList->AddRectFilled( bb.Min, bb.Max, obj.bg_col, rounding );

    float text_x = bb.Min.x + SCALE( 14 );
    if ( icon && icon[0] != '\0' && fonts[icons].get( 16 ) ) {
        const ImVec2 icon_sz = text_size( icons, 16, icon );
        add_text(
            icons,
            16,
            { bb.Min.x + SCALE( 14 ), bb.GetCenter( ).y - icon_sz.y * 0.5f },
            obj.text_col,
            icon
        );
        text_x = bb.Min.x + SCALE( 38 );
    }

    ImFont* label_font = selected && fonts[fontb].get( 13 ) ? fonts[fontb].get( 13 ) : fonts[font].get( 13 );
    if ( !label_font ) label_font = GetFont( );
    const ImVec2 label_sz = label_font->CalcTextSizeA( label_font->FontSize, FLT_MAX, -1.f, label, FindRenderedTextEnd( label ) );
    window->DrawList->AddText(
        label_font,
        label_font->FontSize,
        { text_x, bb.GetCenter( ).y - label_sz.y * 0.5f },
        obj.text_col,
        label,
        FindRenderedTextEnd( label )
    );

    return pressed;
}

void ui::tabs_manager::render( float spacing, bool line ) {
    BeginGroup( );
    {
        PushStyleVar( ImGuiStyleVar_ItemSpacing, { spacing, spacing } );

        for ( int i = 0; i < tabs.size( ); ++i ) {
            tab( i );

            if ( line ) SameLine( );
        }

        PopStyleVar( );
    }
    EndGroup( );
}

bool ui::subtabs_manager::subtab( int num ) {
    auto& label = tabs[cur_page].subtabs[num];

    auto window = GetCurrentWindow( );
    auto id = window->GetID( label );

    ImFont* tab_font = fonts[fontb].get( 13 ) ? fonts[fontb].get( 13 ) : GetFont( );
    const char* label_end = FindRenderedTextEnd( label );
    const ImVec2 text_sz = tab_font->CalcTextSizeA( tab_font->FontSize, FLT_MAX, -1.f, label, label_end );
    const ImVec2 pill_size( text_sz.x + SCALE( 28 ), SCALE( 30 ) );
    ImVec2 p = window->DC.CursorPos;
    ImRect bb( p, p + pill_size );

    ItemSize( bb );
    ItemAdd( bb, id );

    bool hovered, held;
    bool pressed = ButtonBehavior( bb, id, &hovered, &held );

    bool selected = num == tabs[cur_page].next_page;

    if ( pressed && !selected ) {
        content_anim2_dest = 0.f;
        tabs[cur_page].next_page = num;
    }

    struct s {
        float anim = 0;
        float hover = 0;
        float selected = 0;
        ImColor bg_col = 0;
        ImColor border_col = 0;
        ImColor text_col = 0;
    }; auto& obj = anim_obj( label, 5, s{ } );

    obj.anim = anim( obj.anim, 0.f, 1.f, hovered || selected );
    obj.selected = anim( obj.selected, 0.f, 1.f, selected );
    obj.hover = anim( obj.hover, 0.f, 1.f, hovered );
    obj.bg_col = col_anim(
        col_anim( GetColorU32( ImGuiCol_FrameBg ), GetColorU32( ImGuiCol_FrameBgHovered ), obj.hover ),
        GetColorU32( ImGuiCol_Scheme ),
        obj.selected
    );
    obj.border_col = col_anim(
        GetColorU32( ImGuiCol_Border ),
        GetColorU32( ImGuiCol_Scheme ),
        obj.selected
    );
    obj.text_col = col_anim(
        col_anim( GetColorU32( ImGuiCol_TextHovered ), GetColorU32( ImGuiCol_Text ), obj.hover ),
        GetColorU32( ImGuiCol_Text ),
        obj.selected
    );

    const float rounding = SCALE( 8 );
    window->DrawList->AddRectFilled( bb.Min, bb.Max, obj.bg_col, rounding );
    window->DrawList->AddRect( bb.Min, bb.Max, obj.border_col, rounding );
    window->DrawList->AddText(
        tab_font,
        tab_font->FontSize,
        bb.GetCenter( ) - text_sz * 0.5f,
        obj.text_col,
        label,
        label_end
    );

    return pressed;
}

void ui::subtabs_manager::render( float spacing, bool line ) {
    if ( tabs[cur_page].subtabs.empty( ) )
        return;

    BeginGroup( );
    {
        PushStyleVar( ImGuiStyleVar_ItemSpacing, { spacing, spacing } );
        PushStyleVar( ImGuiStyleVar_Alpha, content_anim * GImGui->Style.Alpha );

        for ( int i = 0; i < tabs[cur_page].subtabs.size( ); ++i ) {
            subtab( i );

            if ( line ) SameLine( );
        }

        PopStyleVar( 2 );
    }
    EndGroup( );

    Dummy( ImVec2( 0.f, SCALE( 8 ) ) );
}

bool ui::label_btn( const char* label ) {
    auto window = GetCurrentWindow( );
    auto& style = GetStyle( );
    auto id = window->GetID( label );

    ImVec2 size( CalcTextSize( label, 0, 1 ) );
    ImVec2 p = window->DC.CursorPos;
    ImRect bb( p, p + size );

    ItemSize( bb );
    ItemAdd( bb, id );

    bool hovered, held;
    bool pressed = ButtonBehavior( bb, id, &hovered, &held );

    struct s {
        float hover = 0;
        float held = 0;
        ImColor col = 0;
    }; auto& obj = anim_obj( label, 5, s{ } );

    obj.hover = anim( obj.hover, 0.f, 1.f, hovered );
    obj.held = anim( obj.held, 0.f, 1.f, held );
    obj.col = col_anim( col_anim( GetColorU32( ImGuiCol_TextDisabled ), GetColorU32( ImGuiCol_TextHovered ), obj.hover ), GetColorU32( ImGuiCol_Scheme ), obj.held );

    window->DrawList->AddText( bb.Min, obj.col, label, FindRenderedTextEnd( label ) );

    return pressed;
}

void ui::add_text( fonts_ font, int size, ImVec2 pos, ImColor col, const char* text, const char* text_end ) {
    return GetWindowDrawList( )->AddText( fonts[font].get( size ), fonts[font].get( size )->FontSize, pos, col, text, text_end );
}

int rotation_start_index;
void ui::rotate_start( )
{
    rotation_start_index = GetWindowDrawList( )->VtxBuffer.Size;
}

ImVec2 ui::text_size( fonts_ font, float size, const char* text ) {
    if ( !fonts[font].get( size ) )
        return ImVec2{ 0, 0 };

    return fonts[font].get( size )->CalcTextSizeA( fonts[font].get( size )->FontSize, FLT_MAX, -1, text, FindRenderedTextEnd( text ) );
}

ImVec2 ui::rotation_center( )
{
    ImVec2 l( FLT_MAX, FLT_MAX ), u( -FLT_MAX, -FLT_MAX );

    const auto& buf = GetWindowDrawList( )->VtxBuffer;
    for ( int i = rotation_start_index; i < buf.Size; i++ )
        l = ImMin( l, buf[i].pos ), u = ImMax( u, buf[i].pos );

    return ImVec2( ( l.x + u.x ) / 2, ( l.y + u.y ) / 2 );
}

void ui::rotate_end( float rad, ImVec2 center )
{
    float s = sin( rad ), c = cos( rad );
    center = ImRotate( center, s, c) - center;

    auto& buf = GetWindowDrawList()->VtxBuffer;
    for ( int i = rotation_start_index; i < buf.Size; i++ )
        buf[i].pos = ImRotate( buf[i].pos, s, c ) - center;
}

void ui::handle_alpha_anim( ) {
    const float anim_lerp = std::clamp( 45.f * GetIO( ).DeltaTime, 0.f, 1.f );
    content_anim = ImLerp( content_anim, content_anim_dest, anim_lerp );
    content_anim2 = ImLerp( content_anim2, content_anim2_dest, anim_lerp );
    if ( content_anim < 0.001f ) {
        content_anim_dest = 1.f;
        cur_page = next_tab;
    }

    if ( content_anim2 < 0.001f ) {
        content_anim2_dest = 1.f;
        tabs[cur_page].cur_subtab = tabs[cur_page].next_page;
    }
}

void ui::render_page( ) {
    if ( tabs[cur_page].pages.size( ) == 0 || tabs[cur_page].pages.size( ) <= tabs[cur_page].cur_subtab )
        return;

    if ( next_tab != cur_page ) {
        GetCurrentWindow( )->Scroll.y = GetCurrentWindow( )->scroll_y = 0;
        GetCurrentWindow( )->ScrollTarget.y = 0;
    }

    tabs[cur_page].pages[tabs[cur_page].cur_subtab]( );
}

void ui::add_page( int tab, std::function< void( ) > code ) {
    tabs[tab].pages.emplace_back( code );
}

void ui::child( const char* name, std::function< void( ) > content, ImVec2 size ) {
    auto& style = GImGui->Style;

    add_child( cur_page, tabs[cur_page].cur_subtab, name, 0 );

    if ( g_collect_search_index ) {
        PushItemFlag( ImGuiItemFlags_Search, true );
        content( );
        PopItemFlag( );
        return;
    }

    const float avail_w = ( std::max )( SCALE( 120 ), GetWindowContentRegionMax( ).x - GetWindowContentRegionMin( ).x );
    const float col_gap = style.ItemSpacing.x;
    float target_w = size.x;
    if ( target_w == 0.f ) {
        target_w = ( avail_w - col_gap ) * 0.5f;
    } else if ( target_w < 0.f ) {
        target_w = avail_w;
    }

    const ImVec2 card_padding = SCALE( 20, 18 );
    const bool auto_y = size.y <= 0.f;
    const ImGuiChildFlags child_flags = auto_y
        ? ( ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding )
        : ImGuiChildFlags_AlwaysUseWindowPadding;
    const ImGuiWindowFlags window_flags = auto_y
        ? ( ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground )
        : ImGuiWindowFlags_NoBackground;

    PushStyleVar( ImGuiStyleVar_WindowPadding, card_padding );
    BeginChild( name, ImVec2( target_w, auto_y ? 0.f : size.y ), child_flags, window_flags );
    {
        const ImVec2 wpos = GetWindowPos( );
        const ImVec2 wsz = GetWindowSize( );
        const bool hovered = IsWindowHovered( ImGuiHoveredFlags_AllowWhenBlockedByActiveItem | ImGuiHoveredFlags_ChildWindows );

        struct card_anim {
            float hover = 0.f;
        };
        auto& anim_state = anim_obj( name, 771, card_anim{ } );
        anim_state.hover = anim( anim_state.hover, 0.f, 1.f, hovered, 10.f );

        const ImU32 bg_col = col_anim(
            ImColor( 8, 8, 9, int( 230 * style.Alpha ) ),
            ImColor( 5, 5, 6, int( 245 * style.Alpha ) ),
            anim_state.hover
        );
        const ImU32 border_col = col_anim(
            GetColorU32( ImGuiCol_Scheme, 0.16f ),
            GetColorU32( ImGuiCol_Scheme, 0.36f ),
            anim_state.hover
        );

        GetWindowDrawList( )->AddRectFilled( wpos, wpos + wsz, bg_col, style.ChildRounding );
        GetWindowDrawList( )->AddRect( wpos, wpos + wsz, border_col, style.ChildRounding );

        ImFont* title_font = fonts[fontb].get( 15 ) ? fonts[fontb].get( 15 ) : ( fonts[font].get( 15 ) ? fonts[font].get( 15 ) : GetFont( ) );
        const char* title_end = FindRenderedTextEnd( name );
        const ImVec2 title_sz = title_font->CalcTextSizeA( title_font->FontSize, FLT_MAX, -1.f, name, title_end );
        const ImVec2 cursor = GetCursorScreenPos( );
        GetWindowDrawList( )->AddRectFilled(
            { cursor.x, cursor.y + SCALE( 2 ) },
            { cursor.x + SCALE( 3 ), cursor.y + title_sz.y - SCALE( 2 ) },
            GetColorU32( ImGuiCol_Scheme ),
            SCALE( 2 )
        );
        GetWindowDrawList( )->AddText(
            title_font,
            title_font->FontSize,
            { cursor.x + SCALE( 10 ), cursor.y },
            GetColorU32( ImGuiCol_Text ),
            name,
            title_end
        );
        Dummy( ImVec2( target_w - card_padding.x * 2.f, title_sz.y + SCALE( 6 ) ) );

        PushItemWidth( ( std::max )( SCALE( 40 ), target_w - card_padding.x * 2.f ) );
        PushStyleVar( ImGuiStyleVar_ItemSpacing, SCALE( 10, 10 ) );
        content( );
        PopStyleVar( );
        PopItemWidth( );
    }
    EndChild( );
    PopStyleVar( );
}

bool ui::color_btn( const char* str_id, float col[4], ImVec2 size, bool colorpicker ) {
    auto window = GetCurrentWindow( );
    auto& style = GetStyle( );
    auto id = window->GetID( str_id );
    const std::string picker_window_name = build_popup_window_name( std::string( "color picker##" ).append( std::to_string( id ) ).c_str( ) );
    const std::string context_window_name = build_popup_window_name( std::string( "color context##" ).append( std::to_string( id ) ).c_str( ) );

    ImVec2 p = window->DC.CursorPos;
    ImRect bb( p, p + size );

    ItemSize( bb );
    ItemAdd( bb, id );

    bool hovered, held;
    bool pressed = ButtonBehavior( bb, id, &hovered, &held );
    bool value_changed = false;

    struct s {
        float anim = 0;
        bool open = false;
        float popup_anim = 0.f;
        bool popup = false;
        ImColor col;
    }; auto& obj = anim_obj( id, 110, s{ } );

    if ( pressed ) {
        obj.open = !obj.open;
        if ( obj.open ) obj.popup = false;
    }

    if ( hovered && IsMouseClicked( 1 ) ) {
        obj.popup = !obj.popup;
        if ( obj.popup ) obj.open = false;
    }

    obj.anim = anim( obj.anim, 0.f, 1.f, obj.open );
    obj.popup_anim = anim( obj.popup_anim, 0.f, 1.f, obj.popup );
    obj.col.Value.x = ImLerp( obj.col.Value.x, col[0], GetIO( ).DeltaTime * 17 );
    obj.col.Value.y = ImLerp( obj.col.Value.y, col[1], GetIO( ).DeltaTime * 17 );
    obj.col.Value.z = ImLerp( obj.col.Value.z, col[2], GetIO( ).DeltaTime * 17 );
    obj.col.Value.w = ImLerp( obj.col.Value.w, col[3] * style.Alpha, GetIO( ).DeltaTime * 17 );

    window->DrawList->AddRectFilled( bb.Min, bb.GetCenter( ), col( 144, 144, 144, 1.f ), SCALE( 3 ), ImDrawFlags_RoundCornersTopLeft );
    window->DrawList->AddRectFilled( { bb.GetCenter( ).x, bb.Min.y }, { bb.Max.x, bb.GetCenter( ).y }, col( 211, 211, 211, 1.f ), SCALE( 3 ), ImDrawFlags_RoundCornersTopRight );
    window->DrawList->AddRectFilled( bb.GetCenter( ), bb.Max, col( 144, 144, 144, 1.f ), SCALE( 3 ), ImDrawFlags_RoundCornersBottomRight );
    window->DrawList->AddRectFilled( { bb.Min.x, bb.GetCenter( ).y }, { bb.GetCenter( ).x, bb.Max.y }, col( 211, 211, 211, 1.f ), SCALE( 3 ), ImDrawFlags_RoundCornersBottomLeft );

    window->DrawList->AddRectFilled( bb.Min, bb.Max, obj.col, SCALE( 3 ) );

    if ( obj.anim > 0.01f ) {
        PushStyleColor( ImGuiCol_WindowBg, GetColorU32( ImGuiCol_FrameBg ) );
        PushStyleVar( ImGuiStyleVar_Alpha, obj.anim * GImGui->Style.Alpha );
        PushStyleVar( ImGuiStyleVar_WindowRounding, style.FrameRounding );
        PushStyleVar( ImGuiStyleVar_ItemSpacing, SCALE( 6, 6 ) );
        PushStyleVar( ImGuiStyleVar_WindowPadding, SCALE( 6, 6 ) );
        PushStyleVar( ImGuiStyleVar_WindowBorderSize, 1 );
        Begin( picker_window_name.c_str( ), 0, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings );
        {
            const ImVec2 picker_size = SCALE( 154, 144 );
            const float popup_margin = SCALE( 6 );
            const float display_width = GetIO( ).DisplaySize.x;
            const float display_height = GetIO( ).DisplaySize.y;
            const float popup_y_below = bb.Max.y + SCALE( 10 ) + popup_offset_y( obj.anim );
            const float popup_y_above = bb.Min.y - picker_size.y - SCALE( 5 ) - popup_offset_y( obj.anim );
            const float popup_y = popup_y_below + picker_size.y + popup_margin <= display_height
                ? popup_y_below
                : ( std::max )( popup_margin, popup_y_above );
            const float popup_x_limit = ( std::max )( popup_margin, display_width - picker_size.x - popup_margin );
            const float popup_x = ( std::clamp )( bb.Max.x - picker_size.x, popup_margin, popup_x_limit );
            SetWindowSize( picker_size );
            SetWindowPos( { popup_x, popup_y } );

            BringWindowToFocusFront( GetCurrentWindow( ) );
            BringWindowToDisplayFront( GetCurrentWindow( ) );

            if ( ShouldClosePopupWindow( GetCurrentWindow( ), hovered ) ) obj.open = false;
            if ( IsMouseClicked( 1 ) ) obj.popup = false;

            value_changed = color_picker( picker_window_name.c_str( ), col );
        }
        End( );
        PopStyleVar( 5 );
        PopStyleColor( );
    }

    if ( obj.popup_anim > 0.01f ) {
        PushStyleVar( ImGuiStyleVar_WindowRounding, SCALE( 3 ) );
        PushStyleVar( ImGuiStyleVar_WindowBorderSize, 1 );
        PushStyleVar( ImGuiStyleVar_WindowPadding, SCALE( 10, 10 ) );
        PushStyleVar( ImGuiStyleVar_ItemSpacing, SCALE( 10, 6 ) );
        PushStyleVar( ImGuiStyleVar_Alpha, obj.popup_anim * GImGui->Style.Alpha );
        PushStyleColor( ImGuiCol_WindowBg, GetColorU32( ImGuiCol_FrameBg ) );
        Begin( context_window_name.c_str( ), 0, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiColumnsFlags_NoResize | ImGuiChildFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings );
        {
            const float popup_margin = SCALE( 6 );
            const float display_width = GetIO( ).DisplaySize.x;
            const float popup_width = GetWindowWidth( );
            const float popup_x_limit = ( std::max )( popup_margin, display_width - popup_width - popup_margin );
            const float popup_x = ( std::clamp )( bb.Max.x - popup_width, popup_margin, popup_x_limit );
            SetWindowPos( { popup_x, bb.Max.y + SCALE( 5 ) + popup_offset_y( obj.popup_anim, 8.f ) } );

            BringWindowToFocusFront( GetCurrentWindow( ) );
            BringWindowToDisplayFront( GetCurrentWindow( ) );

            if ( ShouldClosePopupWindow( GetCurrentWindow( ), hovered ) ) obj.popup = false;

            if ( label_btn( std::string( "copy##" ).append( std::to_string( id ) ).c_str( ) ) ) {
                copied_col[0] = col[0];
                copied_col[1] = col[1];
                copied_col[2] = col[2];
                copied_col[3] = col[3];
                obj.popup = false;
                notify::add( "color was copied", notify::notify_info );
            }

            if ( label_btn( std::string( "paste##" ).append( std::to_string( id ) ).c_str( ) ) ) {
                col[0] = copied_col[0];
                col[1] = copied_col[1];
                col[2] = copied_col[2];
                col[3] = copied_col[3];
                value_changed = true;
                obj.popup = false;
                notify::add( "color was pasted", notify::notify_info );
            }
        }
        End( );
        PopStyleColor( );
        PopStyleVar( 5 );
    }

    return value_changed;
}

bool ui::color_edit( const char* label, float col[4] ) {
    if ( !add_widget( label ) ) return false;

    auto window = GetCurrentWindow( );
    const ImVec2 pos = window->DC.CursorPos;
    const float width = CalcItemWidth( );
    const float size = SCALE( 13 );

    GetWindowDrawList( )->AddText( pos + ImVec2{ 0, size * 0.5f - GImGui->FontSize * 0.5f }, GetColorU32( ImGuiCol_Text ), label, FindRenderedTextEnd( label ) );

    window->DC.CursorPos = ImVec2( pos.x + width - size, pos.y );
    const bool changed = color_btn( label, col, ImVec2( size, size ), true );
    const ImVec2 next_pos = window->DC.CursorPos;
    window->DC.CursorPos = ImVec2( pos.x, next_pos.y );
    return changed;
}

bool selectable_text( const char* label, bool selected ) {
    auto window = GetCurrentWindow( );
	auto id = window->GetID( label );
	auto& style = GetStyle( );

    struct s {
        float anim;
        float hover;
        ImColor col;
    }; auto& obj = anim_obj( label, 023, s{ } );

    ImVec2 pos = window->DC.CursorPos;
	ImVec2 label_size = CalcTextSize( label, 0, 1 );
	ImRect bb( window->DC.CursorPos, window->DC.CursorPos + CalcTextSize( label, 0, 1 ) );

    ItemSize( bb );
	ItemAdd( bb, id );

	bool hovered, held;
    bool pressed = ButtonBehavior( bb, id, &hovered, &held );

    obj.anim = anim( obj.anim, 0.f, 1.f, selected );
    obj.hover = anim( obj.hover, 0.f, 1.f, hovered );
    obj.col = col_anim( col_anim( GetColorU32( ImGuiCol_TextDisabled ), GetColorU32( ImGuiCol_TextHovered ), obj.hover ), GetColorU32( ImGuiCol_Scheme ), obj.anim );

    window->DrawList->AddText( bb.Min, obj.col, label, FindRenderedTextEnd( label ) );

    return pressed;
}

bool ui::binder_ex( const char* label, c_key* bind, bool allow_mode_popup ) {

    ImGuiWindow* window = GetCurrentWindow();
    ImGuiContext& g = *GImGui;

    if ( !add_widget( label ) ) return false;

    const ImGuiStyle& style = g.Style;
    const ImGuiID id = window->GetID( label );
    ImGuiIO& io = g.IO;

    if ( bind->mode < 0 || bind->mode > 2 ) {
        bind->mode = 0;
    }

    std::string buf_display = "key: none";
    if ( bind->key != 0 && g.ActiveId != id )
        buf_display = std::string( "key: " ).append( KEY_NAMES[bind->key] );
    else if ( g.ActiveId == id )
        buf_display = "key: ...";

    const ImVec2 key_size = CalcTextSize( buf_display.c_str( ) );

    struct s {
        float anim = 0;
        float hover = 0;
        float active = 0;
        ImColor col = 0;
        float bind_w = 0;
        bool open = false;
        float open_anim = 0.f;
    }; auto& obj = anim_obj( label, 6, s{ } );

    obj.bind_w = ImLerp( obj.bind_w, key_size.x, GetIO( ).DeltaTime * 18.f );

    const ImRect total_bb( window->DC.CursorPos, window->DC.CursorPos + ImVec2{ CalcItemWidth( ), key_size.y + g.Style.FramePadding.y * 2 } );
    const ImRect bb( total_bb.Max - ImVec2{ ( int )obj.bind_w + g.Style.FramePadding.x * 2, key_size.y + g.Style.FramePadding.y * 2 }, total_bb.Max );

    ItemSize( total_bb, style.FramePadding.y);
    ItemAdd( total_bb, id, &bb );

    const bool hovered = ItemHoverable( bb, id, 0 );

    const bool SHOULD_EDIT = hovered && io.MouseClicked[0];

    if ( SHOULD_EDIT ) {
        if ( g.ActiveId != id ) {
            memset( io.MouseDown, 0, sizeof( io.MouseDown ) );
            memset( io.KeysDown, 0, sizeof( io.KeysDown ) );
            bind->key = 58;
        }

        SetActiveID( id, window );
        FocusWindow( window );
    }
    else if ( !hovered && io.MouseClicked[0] && g.ActiveId == id ) {
        ClearActiveID( );
        bind->key = 0;
    }

    bool value_changed = false;
    int key = bind->key;

    if ( g.ActiveId == id ) {
        for ( auto i = 0; i < 5; i++ ) {
            if (io.MouseDown[ i ]) {
                switch ( i ) {
                case 0:
                    key = VK_LBUTTON;
                    break;
                case 1:
                    key = VK_RBUTTON;
                    break;
                case 2:
                    key = VK_MBUTTON;
                    break;
                case 3:
                    key = VK_XBUTTON1;
                    break;
                case 4:
                    key = VK_XBUTTON2;
                }
                value_changed = true;
                ClearActiveID( );
            }
        }

        if ( !value_changed ) {
            for ( auto i = VK_BACK; i <= VK_RMENU; i++ ) {
                if ( io.KeysDown[i] ) {
                    key = i;
                    value_changed = true;
                    ClearActiveID( );
                }
            }
        }

        if (IsKeyPressedMap( ImGuiKey_Escape )) {
            bind->key = 0;
            ClearActiveID( );
        }
        else
            bind->key = key;
    }

    if ( allow_mode_popup && hovered && IsMouseClicked( 1 ) ) obj.open = !obj.open;

    obj.anim = anim( obj.anim, 0.f, 1.f, g.ActiveId == id || hovered );
    obj.active = anim( obj.active, 0.f, 1.f, g.ActiveId == id );
    obj.hover = anim( obj.hover, 0.f, 1.f, hovered );
    obj.col = col_anim( col_anim( GetColorU32( ImGuiCol_TextDisabled ), GetColorU32( ImGuiCol_TextHovered ), obj.hover ), GetColorU32( ImGuiCol_Scheme ), obj.active );
    obj.open_anim = anim( obj.open_anim, 0.f, 1.f, allow_mode_popup && obj.open );

    PushStyleVar( ImGuiStyleVar_FrameBorderSize, 1 );
    RenderFrame( bb.Min, bb.Max, GetColorU32( ImGuiCol_FrameBg ), 1, style.FrameRounding );
    PopStyleVar( );

    window->DrawList->AddText( total_bb.Min + ImVec2{ 0, total_bb.GetHeight( ) / 2 - GImGui->FontSize / 2 }, GetColorU32( ImGuiCol_Text ), label, FindRenderedTextEnd( label ) );

    window->DrawList->AddText( bb.Min + style.FramePadding, obj.col, buf_display.c_str( ) );

    if ( allow_mode_popup && obj.open_anim > 0.01f ) {
        PushStyleVar( ImGuiStyleVar_WindowRounding, GImGui->Style.FrameRounding );
        PushStyleVar( ImGuiStyleVar_WindowBorderSize, 1 );
        PushStyleVar( ImGuiStyleVar_WindowPadding, SCALE( 10, 10 ) );
        PushStyleVar( ImGuiStyleVar_ItemSpacing, SCALE( 10, 6 ) );
        PushStyleVar( ImGuiStyleVar_Alpha, obj.open_anim * GImGui->Style.Alpha );
        PushStyleColor( ImGuiCol_WindowBg, GetColorU32( ImGuiCol_FrameBg ) );

        Begin( label, 0, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiColumnsFlags_NoResize | ImGuiChildFlags_AlwaysAutoResize );
        {
            SetWindowPos( { bb.Max.x - GetWindowWidth( ), bb.Max.y + SCALE( 5 ) + popup_offset_y( obj.open_anim, 8.f ) } );

            BringWindowToFocusFront( GetCurrentWindow( ) );
            BringWindowToDisplayFront( GetCurrentWindow( ) );

            if ( ShouldClosePopupWindow( GetCurrentWindow( ), hovered, true ) ) {
                obj.open = false;
            }

            const std::string hold_id = std::string( "hold" ).append( CalcTextSize( label, 0, 1 ).x > 0 ? "##" : "" ).append( label );
            if ( selectable_text( hold_id.c_str( ), bind->mode == 1 ) ) {
                bind->mode = 1;
                value_changed = true;
                obj.open = false;
            }

            const std::string toggle_id = std::string( "toggle" ).append( CalcTextSize( label, 0, 1 ).x > 0 ? "##" : "" ).append( label );
            if ( selectable_text( toggle_id.c_str( ), bind->mode == 0 ) ) {
                bind->mode = 0;
                value_changed = true;
                obj.open = false;
            }

            const std::string always_on_id = std::string( "always on" ).append( CalcTextSize( label, 0, 1 ).x > 0 ? "##" : "" ).append( label );
            if ( selectable_text( always_on_id.c_str( ), bind->mode == 2 ) ) {
                bind->mode = 2;
                value_changed = true;
                obj.open = false;
            }
        }
        End( );

        PopStyleColor( );
        PopStyleVar( 5 );
    }

    return value_changed;
}

bool ui::binder( const char* label, c_key* bind, bool allow_mode_popup ) {
    PushFont( fonts[font].get( 13 ) );
    PushStyleVar( ImGuiStyleVar_FramePadding, SCALE( 5, 2 ) );
    PushStyleVar( ImGuiStyleVar_FrameRounding, SCALE( 2 ) );
    bool result = binder_ex( label, bind, allow_mode_popup );
    PopStyleVar( 2 );
    PopFont( );
    return result;
}

void ui::multi_select( const char* label, std::vector< multi_select_item >& items, void( *options )( ) ) {
	auto& style = GetStyle( );

    std::string buf;

    buf.clear( );
    for ( size_t i = 0; i < items.size( ); ++i ) {
        if ( items[i] ) {
            buf += items[i].label;
            buf += ", ";
        }
    }

    if ( !buf.empty( ) ) {
        buf.resize( buf.size( ) - 2 );
    }

    if ( CalcTextSize( buf.c_str( ) ).x > SCALE( 100 ) ) {
        for ( int i = 0; i < buf.size( ) - 1; ++i ) {
            if ( CalcTextSize( buf.substr( 0, i + 1 ).c_str( ) ).x > SCALE( 100 ) ) {
                buf.resize( i );
                if ( buf[buf.size( ) - 1] == ',' ) {
                    buf.resize( buf.size( ) - 1 );
                }
                buf.append( ".." );
            }
        }
    }

    combo_ex( label, buf.c_str( ), [&]( ) {
        for ( int i = 0; i < items.size( ); ++i ) {
            if ( selectable( items[i].label, items[i], { GetWindowWidth( ), GImGui->FontSize } ) ) {
                items[i].selected = !items[i];
            }
        }    
    }, false, options );
}

void ui::arrow( ImVec2 pos, ImU32 col, ImGuiDir dir, float scale ) {
    float thickness = ImMax(scale / 5.0f, 1.0f);
    scale -= thickness * 0.5f;
    pos += ImVec2(thickness * 0.25f, thickness * 0.25f);

    float third = scale;

    float rad = ( dir == ImGuiDir_Right ? IM_PI / 4 : dir == ImGuiDir_Down ? IM_PI / -4 : dir == ImGuiDir_Left ? IM_PI * 1.25f : IM_PI * -1.25f );

    rotate_start( );

    GetWindowDrawList( )->PathLineTo(ImVec2(pos.x - third, pos.y));
    GetWindowDrawList( )->PathLineTo(pos);
    GetWindowDrawList( )->PathLineTo(ImVec2(pos.x, pos.y + third));

    GetWindowDrawList( )->PathStroke(col, 0, thickness);

    rotate_end( rad, rotation_center( ) );
}

void ui::settings_btn( const char* str_id, void ( *settings )( ) ) {
    auto window = GetCurrentWindow( );
    auto id = window->GetID( str_id );

    ImRect bb{ window->DC.CursorPos, window->DC.CursorPos + SCALE( 14, 14 ) };

    ItemSize( bb );
    ItemAdd( bb, id );

    bool hovered, held;
    bool pressed = ButtonBehavior( bb, id, &hovered, &held );

    struct s {
        float hover = 0;
        float anim = 0;
        ImColor col = 0;
        bool open = false;
    }; auto& obj = anim_obj( str_id, 521, s{ } );

    if ( pressed ) obj.open = !obj.open;

    obj.hover = anim( obj.hover, 0.f, 1.f, hovered );
    obj.anim = anim( obj.anim, 0.f, 1.f, obj.open );
    obj.col = col_anim( col_anim( GetColorU32( ImGuiCol_TextDisabled ), GetColorU32( ImGuiCol_TextHovered ), obj.hover ), GetColorU32( ImGuiCol_Text ), obj.anim );

    const ImVec2 icon_size = text_size( icons, 12, settings_3_fill );
    add_text( icons, 12, bb.GetCenter( ) - icon_size / 2, obj.col, settings_3_fill );

    if ( obj.anim > 0.01f ) {
        const std::string popup_window_name = build_popup_window_name( str_id );
        PushStyleVar( ImGuiStyleVar_Alpha, obj.anim * GImGui->Style.Alpha );
        PushStyleVar( ImGuiStyleVar_WindowRounding, GImGui->Style.FrameRounding );
        const ImVec2 popup_padding = SCALE( 14, 14 );
        const float min_content_width = SCALE( 230 );
        const float min_popup_width = min_content_width + popup_padding.x * 2.f;
        const float display_width = GetIO( ).DisplaySize.x;
        const float max_popup_width = ( std::max )( min_popup_width, ( std::min )( SCALE( 520 ), display_width - SCALE( 12 ) ) );
        PushStyleVar( ImGuiStyleVar_ItemSpacing, SCALE( 14, 14 ) );
        PushStyleVar( ImGuiStyleVar_WindowPadding, popup_padding );
        PushStyleVar( ImGuiStyleVar_WindowBorderSize, 1 );
        PushStyleColor( ImGuiCol_WindowBg, GetColorU32( ImGuiCol_FrameBg ) );
        PushFont( fonts[font].get( 13 ) );
        SetNextWindowSizeConstraints( ImVec2( min_popup_width, 0.f ), ImVec2( max_popup_width, FLT_MAX ) );
        Begin( popup_window_name.c_str( ), 0, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings );
        {
            auto popup_window = GetCurrentWindow( );
            popup_scope_guard scope_guard( popup_window_name );
            const float popup_width = GetWindowWidth( );
            const float popup_margin = SCALE( 6 );
            const float popup_right_limit = ( std::max )( popup_margin, display_width - popup_width - popup_margin );
            const float popup_x = ( std::clamp )( bb.Max.x - popup_width, popup_margin, popup_right_limit );
            SetWindowPos( { popup_x, bb.Max.y + SCALE( 10 ) + popup_offset_y( obj.anim ) } );

            BringWindowToFocusFront( GetCurrentWindow( ) );
            BringWindowToDisplayFront( GetCurrentWindow( ) );

            if ( ShouldClosePopupWindow( popup_window, hovered || is_scoped_window_hovered( popup_window_name ), true ) ) obj.open = false;

            GetWindowDrawList( )->AddText( GetCurrentWindow( )->DC.CursorPos, GetColorU32( ImGuiCol_Text ), str_id, FindRenderedTextEnd( str_id ) );
            GetWindowDrawList( )->AddRectFilled( GetWindowPos( ) + ImVec2{ 0, GImGui->Style.WindowPadding.y * 2 + GImGui->FontSize }, GetWindowPos( ) + ImVec2{ GetWindowWidth( ), GImGui->Style.WindowPadding.y * 2 + GImGui->FontSize + 1 }, GetColorU32( ImGuiCol_Border ) );
            Dummy( CalcTextSize( str_id, 0, 1 ) );

            PushItemFlag( ImGuiItemFlags_Search, true );
            PushItemWidth( min_content_width );
            SetCursorPosY( GImGui->FontSize + GImGui->Style.WindowPadding.y * 3 );

            settings( );

            PopItemWidth( );
            PopItemFlag( );
        }
        End( );
        PopFont( );
        PopStyleColor( );
        PopStyleVar( 5 );
    }
}

bool ui::button( const char* label, const ImVec2& size_arg, bool secondary ) {
    auto window = GetCurrentWindow( );
    auto id = window->GetID( label );
    auto& style = GetStyle( );

    const char* label_end = FindRenderedTextEnd( label );
    auto label_size = CalcTextSize( label, label_end, true );

    const ImVec2 default_size(
        ( std::max )( label_size.x + SCALE( 28 ), SCALE( 100 ) ),
        SCALE( 34 )
    );
    ImRect bb( window->DC.CursorPos, window->DC.CursorPos + CalcItemSize( size_arg, default_size.x, default_size.y ) );

    ItemSize( bb );
    ItemAdd( bb, id );

    bool hovered, held;
    bool pressed = ButtonBehavior( bb, id, &hovered, &held );

    struct s {
        float hover = 0;
        float held = 0;
        float anim = 0;
        ImColor col = 0;
        ImColor border_col = 0;
        ImColor label_col = 0;
    }; auto& obj = anim_obj( id, 2, s{ } );

    obj.anim = anim( obj.anim, 0.f, 1.f, hovered || held );
    obj.hover = anim( obj.hover, 0.f, 1.f, hovered );
    obj.held = anim( obj.held, 0.f, 1.f, held );

    const float rounding = SCALE( 10 );
    if ( secondary ) {
        obj.col = col_anim(
            ImColor( 0, 0, 0, 0 ),
            GetColorU32( ImGuiCol_Scheme, held ? 0.22f : 0.12f ),
            obj.anim
        );
        obj.border_col = GetColorU32( ImGuiCol_Scheme, hovered ? 1.f : 0.85f );
        obj.label_col = GetColorU32( ImGuiCol_Scheme );

        window->DrawList->AddRectFilled( bb.Min, bb.Max, obj.col, rounding );
        window->DrawList->AddRect( bb.Min, bb.Max, obj.border_col, rounding );
    } else {
        obj.col = col_anim(
            col_anim( GetColorU32( ImGuiCol_Scheme ), GetColorU32( ImGuiCol_Scheme, 0.88f ), obj.hover ),
            GetColorU32( ImGuiCol_Scheme, 0.72f ),
            obj.held
        );
        obj.label_col = GetColorU32( ImGuiCol_Text );

        if ( obj.hover > 0.02f ) {
            window->DrawList->AddRect(
                bb.Min - ImVec2{ SCALE( 1.5f ), SCALE( 1.5f ) },
                bb.Max + ImVec2{ SCALE( 1.5f ), SCALE( 1.5f ) },
                GetColorU32( ImGuiCol_Scheme, 0.35f * obj.hover ),
                rounding + SCALE( 1.5f ),
                0,
                SCALE( 2.f )
            );
        }
        window->DrawList->AddRectFilled( bb.Min, bb.Max, obj.col, rounding );
    }

    ImFont* btn_font = fonts[fontb].get( 13 ) ? fonts[fontb].get( 13 ) : GetFont( );
    const ImVec2 txt_sz = btn_font->CalcTextSizeA( btn_font->FontSize, FLT_MAX, -1.f, label, label_end );
    window->DrawList->AddText( btn_font, btn_font->FontSize, bb.GetCenter( ) - txt_sz * 0.5f, obj.label_col, label, label_end );

    return pressed;
}

bool ui::selectable( const char* label, bool selected, const ImVec2& size_arg ) {
    auto window = GetCurrentWindow( );
    auto id = window->GetID( label );

    struct s {
        float anim;
        float hover;
        ImColor col;
    }; auto& obj = anim_obj( label, 0, s{ } );

    ImRect bb( window->DC.CursorPos, window->DC.CursorPos + CalcItemSize( size_arg, GetWindowWidth( ), GetFrameHeight( ) ) );

    ItemSize( bb );
    ItemAdd( bb, id );

    bool hovered, held;
    bool pressed = ButtonBehavior( bb, id, &hovered, &held );

    obj.anim = anim( obj.anim, 0.f, 1.f, selected );
    obj.hover = anim( obj.hover, 0.f, 1.f, hovered );
    obj.col = col_anim( col_anim( GetColorU32( ImGuiCol_TextHovered ), GetColorU32( ImGuiCol_Text ), obj.hover ), GetColorU32( ImGuiCol_Scheme ), obj.anim );

    if ( obj.hover > 0.02f ) {
        window->DrawList->AddRectFilled( bb.Min, bb.Max, GetColorU32( ImGuiCol_FrameBgHovered, obj.hover * 0.7f ), SCALE( 4 ) );
    }
    window->DrawList->AddText( { bb.Min.x + SCALE( 12 ), bb.GetCenter( ).y - GImGui->FontSize / 2 }, obj.col, label, FindRenderedTextEnd( label ) );

    return pressed;
}

void ui::combo_ex( const char* label, const char* buf, std::function< void( ) > popup, bool close_popup, void( *options )( ) ) {
    auto window = GetCurrentWindow( );
    auto id = window->GetID( label );
    auto& style = GetStyle( );

    if ( !add_widget( label ) ) return;

    struct s {
        float anim;
        float rad;
        float hover;
        float open;
        ImColor col;
    }; auto& obj = anim_obj( label, 0, s{ } );

    const float item_w = ( std::max )( SCALE( 100 ), CalcItemWidth( ) );
    const bool inline_row = item_w >= SCALE( 265 );
    const ImVec2 pos = window->DC.CursorPos;

    ImRect total_bb;
    ImRect bb;
    if ( inline_row ) {
        const float row_h = SCALE( 34 );
        const float gear_reserve = options != nullptr ? SCALE( 22 ) : 0.f;
        const float box_w = ImClamp( item_w * 0.48f, SCALE( 130 ), SCALE( 195 ) );
        const float box_h = SCALE( 28 );
        total_bb = ImRect( pos, pos + ImVec2( item_w, row_h ) );
        const float box_right = pos.x + item_w - gear_reserve;
        const float box_y = pos.y + ( row_h - box_h ) * 0.5f;
        bb = ImRect( { box_right - box_w, box_y }, { box_right, box_y + box_h } );
    } else {
        const float box_h = SCALE( 26 );
        total_bb = ImRect( pos, pos + ImVec2( item_w, SCALE( 16 ) + style.ItemInnerSpacing.y + box_h ) );
        bb = ImRect( { pos.x, total_bb.Max.y - box_h }, total_bb.Max );
    }

    ItemSize( total_bb );
    ItemAdd( total_bb, id );

    bool hovered, held;
    bool pressed = ButtonBehavior( bb, id, &hovered, &held );

    if ( pressed ) obj.open = !obj.open;

    obj.anim = anim( obj.anim, 0.f, 1.f, obj.open );
    obj.hover = anim( obj.hover, 0.f, 1.f, hovered );
    obj.rad = anim( obj.rad, IM_PI / 2, IM_PI * 1.5f, obj.open );
    obj.col = col_anim( col_anim( GetColorU32( ImGuiCol_TextHovered ), GetColorU32( ImGuiCol_Text ), obj.hover ), GetColorU32( ImGuiCol_Text ), obj.anim );

    const float rounding = SCALE( 8 );
    const ImU32 border_col = col_anim(
        GetColorU32( ImGuiCol_Border ),
        GetColorU32( ImGuiCol_Scheme ),
        ImMax( obj.anim, obj.hover * 0.5f )
    );
    window->DrawList->AddRectFilled( bb.Min, bb.Max, GetColorU32( ImGuiCol_FrameBg ), rounding, !obj.open ? ImDrawFlags_RoundCornersAll : ImDrawFlags_RoundCornersTop );
    window->DrawList->AddRect( bb.Min, bb.Max, border_col, rounding, !obj.open ? ImDrawFlags_RoundCornersAll : ImDrawFlags_RoundCornersTop );

    rotate_start( );
    arrow( { bb.Max.x - SCALE( 13 ), bb.GetCenter( ).y - SCALE( 2 ) - obj.anim }, col_anim( col_anim( GetColorU32( ImGuiCol_TextDisabled ), GetColorU32( ImGuiCol_TextHovered ), obj.hover ), GetColorU32( ImGuiCol_Scheme ), obj.anim ), ImGuiDir_Down, 5 );
    rotate_end( obj.rad, rotation_center( ) );

    const char* label_end = FindRenderedTextEnd( label );
    if ( inline_row ) {
        const float text_y = total_bb.GetCenter( ).y - SCALE( 6.5f );
        const ImVec2 label_clip_max( bb.Min.x - SCALE( 8 ), total_bb.Max.y );
        window->DrawList->PushClipRect( total_bb.Min, label_clip_max, true );
        add_text( font, 13, { total_bb.Min.x, text_y }, GetColorU32( ImGuiCol_Text ), label, label_end );
        window->DrawList->PopClipRect( );
    } else {
        add_text( font, 13, total_bb.Min, GetColorU32( ImGuiCol_Text ), label, label_end );
    }

    const ImVec2 value_clip_max( bb.Max.x - SCALE( 22 ), bb.Max.y );
    window->DrawList->PushClipRect( bb.Min, value_clip_max, true );
    add_text( font, 13, { bb.Min.x + SCALE( 10 ), bb.GetCenter( ).y - SCALE( 6.5f ) }, GetColorU32( ImGuiCol_Text ), buf, FindRenderedTextEnd( buf ) );
    window->DrawList->PopClipRect( );

    if ( options != nullptr ) {
        ImVec2 old_pos = window->DC.CursorPos;
        window->DC.CursorPos = inline_row
            ? ImVec2{ total_bb.Max.x - SCALE( 14 ), total_bb.GetCenter( ).y - SCALE( 7 ) }
            : ImVec2{ total_bb.Min.x + item_w - SCALE( 14 ), total_bb.Min.y - SCALE( 1 ) };
        BeginChild( std::string( label ).append( "settings" ).c_str( ), SCALE( 14, 14 ), 0, ImGuiWindowFlags_NoBackground );
        ui::settings_btn( std::string( label ).append( "##settings" ).c_str( ), options );
        EndChild( );
        window->DC.CursorPos = old_pos;
    }

    if ( obj.anim > 0.05f ) {
        PushStyleVar( ImGuiStyleVar_ItemSpacing, { 0, 4 } );
        PushStyleVar( ImGuiStyleVar_WindowPadding, { 0, 4 } );
        PushStyleVar( ImGuiStyleVar_Alpha, obj.anim * GImGui->Style.Alpha );
        Begin( label, 0, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoBackground );
        {
            SetWindowSize( { bb.GetWidth( ), ( GetCurrentWindow( )->ContentSize.y + SCALE( 8 ) ) * obj.anim } );
            SetWindowPos( { bb.Min.x, bb.Max.y + popup_offset_y( obj.anim, 6.f ) } );

            BringWindowToFocusFront( GetCurrentWindow( ) );
            BringWindowToDisplayFront( GetCurrentWindow( ) );

            GetWindowDrawList( )->AddRectFilled( GetWindowPos( ), GetWindowPos( ) + GetWindowSize( ), GetColorU32( ImGuiCol_FrameBg ), rounding, ImDrawFlags_RoundCornersBottom );
            GetWindowDrawList( )->AddRect( GetWindowPos( ), GetWindowPos( ) + GetWindowSize( ), GetColorU32( ImGuiCol_Scheme, 0.5f ), rounding, ImDrawFlags_RoundCornersBottom );

            if ( !close_popup ) {
                if ( ShouldClosePopupWindow( GetCurrentWindow( ), hovered ) ) obj.open = false;
            }

            SetCursorPosY( SCALE( 4 ) );
            BeginGroup( );
            {
                popup( );
            }
            EndGroup( );

            if ( close_popup ) {
                if ( IsMouseReleased( 0 ) && obj.anim > 0.9f ) obj.open = false;
            }
        }
        End( );
        PopStyleVar( 3 );
    }
}

template < typename T >
bool ui::slider( const char* label, T* v, T min, T max, const char* format ) {
    if ( !add_widget( label ) ) return false;

    auto window = GetCurrentWindow( );
    auto id = window->GetID( label );

    const float item_w = ( std::max )( SCALE( 100 ), CalcItemWidth( ) );
    const float header_h = SCALE( 16 );
    const float track_h = SCALE( 6 );
    const float hit_h = SCALE( 16 );
    ImRect total_bb{ window->DC.CursorPos, window->DC.CursorPos + ImVec2{ item_w, header_h + SCALE( 6 ) + hit_h } };
    const float track_cy = total_bb.Max.y - hit_h * 0.5f;
    ImRect bb{ { total_bb.Min.x, track_cy - hit_h * 0.5f }, { total_bb.Max.x, track_cy + hit_h * 0.5f } };
    ImRect track_bb{ { total_bb.Min.x, track_cy - track_h * 0.5f }, { total_bb.Max.x, track_cy + track_h * 0.5f } };

    ItemSize( total_bb );
    ItemAdd( total_bb, id );

    bool result = false;

    bool hovered, held;
    ButtonBehavior( bb, id, &hovered, &held );

    struct s {
        float anim;
        float hover;
        float held;
        float val_anim;
    }; auto& obj = anim_obj( label, 032, s{ } );

    obj.anim = anim( obj.anim, 0.f, 1.f, hovered || held );
    obj.hover = anim( obj.hover, 0.f, 1.f, hovered );
    obj.held = anim( obj.held, 0.f, 1.f, held );
    const float denom = ( max - min ) != T( 0 ) ? float( max - min ) : 1.f;
    const float ratio = ImClamp( float( *v - min ) / denom, 0.f, 1.f );
    obj.val_anim = ImLerp( obj.val_anim, ratio * track_bb.GetWidth( ), GetIO( ).DeltaTime * 17.f );

    if ( held ) {
        const float t = ImClamp( ( GetIO( ).MousePos.x - track_bb.Min.x ) / track_bb.GetWidth( ), 0.f, 1.f );
        *v = ImClamp( T( min + t * ( max - min ) ), min, max );
        result = true;
    }

    char buf[64];
    ImFormatString( buf, sizeof( buf ), format, *v );

    const float track_rounding = track_h * 0.5f;
    window->DrawList->AddRectFilled( track_bb.Min, track_bb.Max, GetColorU32( ImGuiCol_Border ), track_rounding );
    if ( obj.val_anim > 1.f ) {
        window->DrawList->AddRectFilled( track_bb.Min, { track_bb.Min.x + obj.val_anim, track_bb.Max.y }, GetColorU32( ImGuiCol_Scheme ), track_rounding );
    }

    const float thumb_x = ImClamp( track_bb.Min.x + obj.val_anim, track_bb.Min.x + SCALE( 6 ), track_bb.Max.x - SCALE( 6 ) );
    const float thumb_r = SCALE( 7.f ) + SCALE( 1.2f ) * obj.anim;
    window->DrawList->AddCircleFilled( { thumb_x, track_cy }, thumb_r + SCALE( 3.5f ) * ( 0.45f + 0.55f * obj.anim ), GetColorU32( ImGuiCol_Scheme, 0.25f + 0.15f * obj.anim ), 20 );
    window->DrawList->AddCircleFilled( { thumb_x, track_cy }, thumb_r, GetColorU32( ImGuiCol_Scheme ), 20 );

    add_text( font, 13, total_bb.Min, GetColorU32( ImGuiCol_Text ), label, FindRenderedTextEnd( label ) );
    const ImVec2 val_sz = text_size( fontb, 13, buf );
    ImFont* val_font = fonts[fontb].get( 13 ) ? fonts[fontb].get( 13 ) : GetFont( );
    window->DrawList->AddText(
        val_font,
        val_font->FontSize,
        { total_bb.Max.x - val_sz.x, total_bb.Min.y },
        GetColorU32( ImGuiCol_Scheme ),
        buf
    );

    return result;
}

bool ui::slider_int( const char* label, int* v, int min, int max, const char* format ) {
    return slider< int >( label, v, min, max, format );
}

bool ui::slider_float( const char* label, float* v, float min, float max, const char* format ) {
    return slider< float >( label, v, min, max, format );
}

bool ui::checkbox( const char* label, bool* v, c_key* key, std::vector< float* > col, void( *options )( ), const char* tooltip ) {
    auto window = GetCurrentWindow( );
    auto id = window->GetID( label );
    auto& style = GetStyle( );
    const float w = ( std::max )( SCALE( 100 ), CalcItemWidth( ) );

    if ( !add_widget( label ) ) return false;

    const float row_h = SCALE( 26 );
    const float switch_w = SCALE( 38 );
    const float switch_h = SCALE( 20 );
    const ImVec2 pos = window->DC.CursorPos;
    const ImVec2 label_size = CalcTextSize( label, 0, true );
    const ImRect total_bb( pos, pos + ImVec2( w, row_h ) );

    const ImVec2 switch_min( total_bb.Max.x - switch_w, total_bb.GetCenter( ).y - switch_h * 0.5f );
    const ImRect switch_bb( switch_min, switch_min + ImVec2( switch_w, switch_h ) );

    struct s {
        float anim = 0;
        float hover = 0;
        float enabled = 0;
        ImColor label_col = 0;
        ImColor track_col = 0;
        float bind_w = 0;
    }; auto& obj = anim_obj( label, 0, s{ } );

    float controls_left = switch_bb.Min.x;
    if ( !col.empty( ) ) {
        const float col_group_w = SCALE( 21 ) * col.size( ) - SCALE( 8 );
        controls_left -= SCALE( 8 ) + col_group_w;
    }
    if ( key ) {
        obj.bind_w = ImLerp( obj.bind_w, ui::text_size( font, 13, std::string( "key: " ).append( KEY_NAMES[key->key] ).c_str( ) ).x, GetIO( ).DeltaTime * 18.f );
        const float bind_width = ImMax( SCALE( 52 ), style.FramePadding.x * 2 + ( int )obj.bind_w );
        controls_left -= SCALE( 8 ) + bind_width;
    }
    if ( options != nullptr ) {
        controls_left -= SCALE( 8 ) + SCALE( 14 );
    }

    const float tooltip_space = tooltip != nullptr ? SCALE( 20 ) : 0.f;
    const float label_max_x = ( std::max )( pos.x + SCALE( 24 ), controls_left - SCALE( 8 ) - tooltip_space );
    const ImRect label_bb( pos, { ( std::min )( pos.x + label_size.x + SCALE( 8 ), label_max_x ), total_bb.Max.y } );

    ItemSize( total_bb );
    ItemAdd( total_bb, id );

    bool hovered_lbl = false, held_lbl = false;
    const bool pressed_lbl = ButtonBehavior( label_bb, id, &hovered_lbl, &held_lbl );

    PushID( label );
    const ImGuiID switch_id = window->GetID( "##switch" );
    bool hovered_sw = false, held_sw = false;
    const bool pressed_sw = ButtonBehavior( switch_bb, switch_id, &hovered_sw, &held_sw );
    PopID( );

    const bool hovered = hovered_lbl || hovered_sw;
    const bool pressed = pressed_lbl || pressed_sw;
    if ( pressed ) {
        *v = !*v;
    }

    obj.anim = anim( obj.anim, 0.f, 1.f, hovered || *v );
    obj.hover = anim( obj.hover, 0.f, 1.f, hovered );
    obj.enabled = anim( obj.enabled, 0.f, 1.f, *v );
    obj.label_col = col_anim(
        col_anim( GetColorU32( ImGuiCol_TextHovered ), GetColorU32( ImGuiCol_Text ), obj.hover ),
        GetColorU32( ImGuiCol_Text ),
        obj.enabled
    );
    obj.track_col = col_anim(
        GetColorU32( ImGuiCol_Border ),
        GetColorU32( ImGuiCol_Scheme ),
        obj.enabled
    );

    const float track_rounding = switch_h * 0.5f;
    window->DrawList->AddRectFilled( switch_bb.Min, switch_bb.Max, obj.track_col, track_rounding );

    const float knob_d = SCALE( 14 );
    const float knob_pad = ( switch_h - knob_d ) * 0.5f;
    const float knob_x = ImLerp( switch_bb.Min.x + knob_pad, switch_bb.Max.x - knob_pad - knob_d, obj.enabled );
    const ImVec2 knob_center( knob_x + knob_d * 0.5f, switch_bb.GetCenter( ).y );
    window->DrawList->AddCircleFilled( knob_center, knob_d * 0.5f, GetColorU32( ImGuiCol_Text ), 16 );

    window->DrawList->PushClipRect( pos, { label_max_x, total_bb.Max.y }, true );
    window->DrawList->AddText( { pos.x, total_bb.GetCenter( ).y - label_size.y * 0.5f }, obj.label_col, label, FindRenderedTextEnd( label ) );
    window->DrawList->PopClipRect( );

    float right_cursor = switch_bb.Min.x;

    if ( !col.empty( ) ) {
        const ImVec2 old_pos = window->DC.CursorPos;
        const float col_group_w = SCALE( 21 ) * col.size( ) - SCALE( 8 );
        right_cursor -= SCALE( 8 ) + col_group_w;
        window->DC.CursorPos = ImVec2{ right_cursor, total_bb.GetCenter( ).y - SCALE( 6.5f ) };

        BeginChild( std::string( label ).append( "colors" ).c_str( ), { col_group_w, SCALE( 13 ) }, 0, ImGuiWindowFlags_NoBackground );
        for ( int i = 0; i < col.size( ); ++i ) {
            ui::color_btn( std::string( label ).append( "##" ).append( std::to_string( i ) ).c_str( ), col[i], SCALE( 13, 13 ) );
            SameLine( 0, SCALE( 8 ) );
        }
        EndChild( );
        window->DC.CursorPos = old_pos;
    }

    if ( key ) {
        const ImVec2 old_pos = window->DC.CursorPos;
        const float bind_width = ImMax( SCALE( 52 ), style.FramePadding.x * 2 + ( int )obj.bind_w );
        right_cursor -= SCALE( 8 ) + bind_width;
        window->DC.CursorPos = ImVec2{ right_cursor, total_bb.GetCenter( ).y - SCALE( 17 ) * 0.5f };

        PushStyleVar( ImGuiStyleVar_WindowPadding, ImVec2( 0, 0 ) );
        BeginChild( std::string( label ).append( "binder" ).c_str( ), { bind_width, SCALE( 17 ) }, 0, ImGuiWindowFlags_NoBackground );
        ui::binder( std::string( "##" ).append( label ).append( "binder" ).c_str( ), key, true );
        EndChild( );
        PopStyleVar( );
        window->DC.CursorPos = old_pos;
    }

    if ( options != nullptr ) {
        const ImVec2 old_pos = window->DC.CursorPos;
        right_cursor -= SCALE( 8 ) + SCALE( 14 );
        window->DC.CursorPos = ImVec2{ right_cursor, total_bb.GetCenter( ).y - SCALE( 7 ) };

        BeginChild( std::string( label ).append( "settings" ).c_str( ), SCALE( 14, 14 ), 0, ImGuiWindowFlags_NoBackground );
        ui::settings_btn( std::string( label ).append( "##settings" ).c_str( ), options );
        EndChild( );
        window->DC.CursorPos = old_pos;
    }

    if ( tooltip != nullptr ) {
        const float tip_x = ( std::min )( pos.x + label_size.x + SCALE( 8 ), label_max_x + SCALE( 4 ) );
        ui::tooltip( std::string( label ).append( "tooltip" ).c_str( ), tooltip, { tip_x, total_bb.GetCenter( ).y - SCALE( 6.5f ) } );
    }

    window->DrawList->AddLine(
        { total_bb.Min.x, total_bb.Max.y + SCALE( 3 ) },
        { total_bb.Max.x, total_bb.Max.y + SCALE( 3 ) },
        GetColorU32( ImGuiCol_Border, 0.35f )
    );

    return pressed;
}

void ui::tooltip( const char* str_id, const char* text, ImVec2 pos ) {
    auto window = GetCurrentWindow( );
    auto id = window->GetID( str_id );

    ImRect bb{ pos, pos + SCALE( 13, 13 ) };

    struct s {
        float anim = 0;
        float time = 0;
        ImColor col = 0;
    }; auto& obj = anim_obj( str_id, 521, s{ } );

    if ( IsMouseHoveringRect( bb.Min, bb.Max ) ) {
        obj.time += GetIO( ).DeltaTime;
    } else {
        obj.time = 0;
    }

    obj.anim = anim( obj.anim, 0.f, 1.f, IsMouseHoveringRect( bb.Min, bb.Max ) && obj.time > 0.3f );
    obj.col =  col_anim( GetColorU32( ImGuiCol_TextDisabled ), GetColorU32( ImGuiCol_TextHovered ), obj.anim );

    add_text( icons, 13, bb.Min, obj.col, question_line );

    const float tooltip_offset = popup_offset_y( obj.anim, 6.f );
    const ImVec2 tooltip_min = { bb.Min.x, bb.Max.y + SCALE( 8 ) + tooltip_offset };
    const ImVec2 tooltip_pad = { GImGui->Style.FramePadding.x * 2, GImGui->Style.FramePadding.y * 2 };
    const ImVec2 tooltip_max = tooltip_min + tooltip_pad + text_size( font, 13, text );

    GetForegroundDrawList( )->AddRectFilled( tooltip_min, tooltip_max, GetColorU32( ImGuiCol_FrameBg, obj.anim ), GImGui->Style.FrameRounding );
    GetForegroundDrawList( )->AddRect( tooltip_min, tooltip_max, GetColorU32( ImGuiCol_Border, obj.anim ), GImGui->Style.FrameRounding );
    GetForegroundDrawList( )->AddText( tooltip_min + ImVec2{ GImGui->Style.FramePadding.x, GImGui->Style.FramePadding.y }, GetColorU32( ImGuiCol_Text, obj.anim ), text );
}

bool ui::combo( const char* label, int* v, std::vector< const char* > items, void( *options )( ) ) {
    bool result = false;

    combo_ex( label, items[*v], [&]( ) {
        for ( int i = 0; i < items.size( ); ++i ) {
            if ( selectable( items[i], i == *v, { GetWindowWidth( ), GImGui->FontSize } ) ) {
                *v = i;
                result = true;
            }
        }
    }, true, options );

    return result;
}

void dl::window::draw_bg( ImColor col, float rounding, ImDrawFlags flags ) {
    GetWindowDrawList( )->AddRectFilled( GetWindowPos( ), GetWindowPos( ) + GetWindowSize( ), col, rounding, flags );
}

void dl::window::border( int bord, ImColor col ) {
    if ( bord & border_right ) {
        GetWindowDrawList( )->AddRectFilled( GetWindowPos( ) + ImVec2{ GetWindowWidth( ) - 1, 0 }, GetWindowPos( ) + GetWindowSize( ), col );
    }

    if ( bord & border_top ) {
        GetWindowDrawList( )->AddRectFilled( GetWindowPos( ), GetWindowPos( ) + ImVec2{ GetWindowWidth( ), 1 }, col );
    }

    if ( bord & border_left ) {
        GetWindowDrawList( )->AddRectFilled( GetWindowPos( ), GetWindowPos( ) + ImVec2{ 1, GetWindowHeight( ) }, col );
    }

    if ( bord & border_bottom ) {
        GetWindowDrawList( )->AddRectFilled( GetWindowPos( ) + ImVec2{ 0, GetWindowHeight( ) - 1 }, GetWindowPos( ) + GetWindowSize( ), col );
    }
}

void ui::styles( ) {
    auto &style = GImGui->Style;

    style.WindowRounding = SCALE( 16 );
    style.WindowPadding = ImVec2{ 0, 0 };
    style.WindowBorderSize = 1.f;

    style.FrameRounding = SCALE( 8 );
    style.FramePadding = SCALE( 10, 6 );
    style.FrameBorderSize = 1.f;

    style.PopupRounding = SCALE( 8 );
    style.PopupBorderSize = 1.f;

    style.ChildRounding = SCALE( 16 );
    style.ChildBorderSize = 1.f;

    style.ItemSpacing = SCALE( 16, 16 );
    style.ItemInnerSpacing = SCALE( 8, 8 );

    style.ScrollbarRounding = SCALE( 6 );
    style.ScrollbarSize = SCALE( 6 );
    style.WindowMinSize = ImVec2{ 1, 1 };
}

void ui::colors( ) {
    ImVec4* colors = GImGui->Style.Colors;

    colors[ImGuiCol_Scheme]                 = ImColor( menu_col[0], menu_col[1], menu_col[2], menu_col[3] );

    colors[ImGuiCol_Text]                   = ImColor( 255, 255, 255 );
    colors[ImGuiCol_TextHovered]            = ImColor( 185, 185, 192 );
    colors[ImGuiCol_TextDisabled]           = ImColor( 142, 142, 150 );

    colors[ImGuiCol_WindowBg]               = ImColor( 14, 14, 14 );
    colors[ImGuiCol_ChildBg]                = ImColor( 10, 10, 10 );
    colors[ImGuiCol_FrameBg]                = ImColor( 29, 29, 29 );
    colors[ImGuiCol_FrameBgHovered]         = ImColor( 38, 38, 42 );
    colors[ImGuiCol_FrameBgActive]          = ImColor( 46, 46, 46 );
    colors[ImGuiCol_PopupBg]                = ImColor( 22, 22, 24 );
    colors[ImGuiCol_Border]                 = ImColor( 46, 46, 46 );
    colors[ImGuiCol_CheckMark]              = ImColor( 255, 255, 255 );
    colors[ImGuiCol_SliderGrab]             = colors[ImGuiCol_Scheme];
    colors[ImGuiCol_TextSelectedBg]         = ImColor( colors[ImGuiCol_Scheme].x, colors[ImGuiCol_Scheme].y, colors[ImGuiCol_Scheme].z, 0.16f );
    colors[ImGuiCol_Header]                 = ImColor( colors[ImGuiCol_Scheme].x, colors[ImGuiCol_Scheme].y, colors[ImGuiCol_Scheme].z, 0.25f );
    colors[ImGuiCol_HeaderHovered]          = ImColor( colors[ImGuiCol_Scheme].x, colors[ImGuiCol_Scheme].y, colors[ImGuiCol_Scheme].z, 0.40f );
    colors[ImGuiCol_HeaderActive]           = ImColor( colors[ImGuiCol_Scheme].x, colors[ImGuiCol_Scheme].y, colors[ImGuiCol_Scheme].z, 0.55f );
    colors[ImGuiCol_Tab]                    = ImColor( 29, 29, 29 );

    colors[ImGuiCol_Button]                 = colors[ImGuiCol_Scheme];
    colors[ImGuiCol_ButtonHovered]          = ImColor( colors[ImGuiCol_Scheme].x * 0.90f, colors[ImGuiCol_Scheme].y * 0.90f, colors[ImGuiCol_Scheme].z * 0.90f, 1.f );
    colors[ImGuiCol_ButtonActive]           = ImColor( colors[ImGuiCol_Scheme].x * 0.78f, colors[ImGuiCol_Scheme].y * 0.78f, colors[ImGuiCol_Scheme].z * 0.78f, 1.f );

    colors[ImGuiCol_ScrollbarGrab]          = ImColor( 46, 46, 46 );
    colors[ImGuiCol_ScrollbarGrabHovered]   = colors[ImGuiCol_Scheme];
    colors[ImGuiCol_ScrollbarGrabActive]    = colors[ImGuiCol_Scheme];
    colors[ImGuiCol_BorderShadow]           = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    colors[ImGuiCol_ResizeGrip]             = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    colors[ImGuiCol_ResizeGripHovered]      = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    colors[ImGuiCol_ResizeGripActive]       = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    colors[ImGuiCol_Separator]              = colors[ImGuiCol_Border];
    colors[ImGuiCol_SeparatorHovered]       = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    colors[ImGuiCol_SeparatorActive]        = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    colors[ImGuiCol_WindowShadow]           = ImColor{ 0, 0, 0, 0 };
    colors[ImGuiCol_ScrollbarBg]            = ImVec4(0.02f, 0.02f, 0.02f, 0.0f);
}
