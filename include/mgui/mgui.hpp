// A thin, header-only C++ wrapper over the C API.
//
// The wrapper doesn't use the heap, STL containers, exceptions, or RTTI.
// A wrapper object is a non-owning handle. Copying it copies the pointer, and
// letting it go out of scope doesn't delete the widget. To delete a widget,
// call remove().
//
// The C++ setters have the same safety as the C functions. A setter does
// nothing if the handle is empty, deleted, or the wrong kind of widget.
#ifndef MGUI_HPP
#define MGUI_HPP

#include "mgui.h"

namespace mgui
{
    using Color = mg_color_t;
    constexpr Color rgb(uint8_t r, uint8_t g, uint8_t b) { return MG_RGB(r, g, b); }

    // Style presets. Each one keeps the current font.
    inline void light_style() { mg_style_light(); }
    inline void dark_style() { mg_style_dark(); }
    inline void mono_style() { mg_style_mono(); }
    inline void mui_light_style() { mg_style_mui_light(); }
    inline void mui_dark_style() { mg_style_mui_dark(); }

    // Installs a function that receives library errors, such as a transfer that
    // timed out. Pass nullptr to remove it.
    inline void on_error(mg_error_cb_t handler, void* user = nullptr) { mg_set_error_handler(handler, user); }

#if MG_CFG_MULTITOUCH
    // Reports a second touch point. See mg_input_pointer2().
    inline void pointer2(int16_t x, int16_t y, bool pressed) { mg_input_pointer2(x, y, pressed); }
    // The state of the pinch. The pointer stays valid.
    inline const mg_pinch_t& pinch() { return *mg_pinch(); }
#endif
#if MG_CFG_SWIPE
    // The most recent swipe. Read it inside the MG_EV_SWIPE callback.
    inline const mg_gesture_t& gesture() { return *mg_gesture(); }
#endif

    class Obj
    {
    public:
        Obj(mg_obj_t* h = nullptr) : h_(h) {}
        mg_obj_t* handle() const { return h_; }
        explicit operator bool() const { return h_ != nullptr; }

        Obj& pos(int16_t x, int16_t y) { mg_obj_set_pos(h_, x, y); return *this; }
        Obj& size(int16_t w, int16_t h) { mg_obj_set_size(h_, w, h); return *this; }
        Obj& font(const mg_font_t& f) { mg_obj_set_font(h_, &f); return *this; }
        Obj& hidden(bool v) { mg_obj_set_hidden(h_, v); return *this; }
        Obj& enabled(bool v) { mg_obj_set_enabled(h_, v); return *this; }
#if MG_CFG_OPACITY
        uint8_t opacity() const { return mg_obj_opacity(h_); }
#endif
        // Deletes the widget. This is safe inside an event callback. The
        // library frees the memory after the running handler returns.
        void remove() { mg_obj_delete(h_); h_ = nullptr; }

#if MG_USE_GRID
        Obj& place(uint8_t row, uint8_t col, mg_align_t align = MG_ALIGN_FILL)
        {
            mg_grid_place(h_, row, col, align);
            return *this;
        }
#endif

        // Sets a C-style callback.
        Obj& on(mg_event_cb_t cb, void* user = nullptr) { mg_obj_set_callback(h_, cb, user); return *this; }

        // Sets a member function as the callback: obj.on<App, &App::save>(app);
        template <class T, void (T::*Method)(Obj, mg_event_t)>
        Obj& on(T& self)
        {
            return on([](mg_obj_t* o, mg_event_t ev, void* u) { (static_cast<T*>(u)->*Method)(Obj(o), ev); }, &self);
        }

        // Sets a lambda or functor as the callback. You keep it alive:
        // auto f = [&](Obj, mg_event_t) {...}; obj.on(f);
        template <class F>
        Obj& on(F& f)
        {
            return on([](mg_obj_t* o, mg_event_t ev, void* u) { (*static_cast<F*>(u))(Obj(o), ev); }, &f);
        }

    protected:
        mg_obj_t* h_;
    };

    inline Obj screen() { return Obj(mg_screen()); }
#if MG_USE_DIALOG
    // Opens a modal message box. Read the result with mg_dialog_choice() inside the
    // callback, because the dialog deletes itself after a button press.
    inline Obj dialog(const char* title, const char* message, const char* const* buttons, uint8_t count)
    {
        return Obj(mg_dialog_create(title, message, buttons, count));
    }
    template <uint8_t N>
    inline Obj dialog(const char* title, const char* message, const char* const (&buttons)[N])
    {
        return Obj(mg_dialog_create(title, message, buttons, N));
    }
    inline int8_t dialog_choice(Obj d) { return mg_dialog_choice(d.handle()); }
#endif

#if MG_USE_LABEL
    struct Label : Obj
    {
        Label(Obj parent, const char* text) : Obj(mg_label_create(parent.handle(), text)) {}
        Label& text(const char* t) { mg_label_set_text(h_, t); return *this; }
        const char* text() const { return mg_label_text(h_); }
        Label& font(const mg_font_t& f) { mg_label_set_font(h_, &f); return *this; }
        Label& align(mg_text_align_t a) { mg_label_set_align(h_, a); return *this; }
        Label& color(mg_color_t c) { mg_label_set_color(h_, c); return *this; }
        Label& wrap(mg_wrap_t w) { mg_label_set_wrap(h_, w); return *this; }
#if MG_CFG_TEXT_SPACING
        Label& spacing(int8_t letter, int8_t line = 0) { mg_label_set_spacing(h_, letter, line); return *this; }
#endif
    };
#endif
#if MG_USE_BUTTON
    struct Button : Obj
    {
        Button(Obj parent, const char* text) : Obj(mg_button_create(parent.handle(), text)) {}
        Button& text(const char* t) { mg_button_set_text(h_, t); return *this; }
        const char* text() const { return mg_button_text(h_); }
    };
#endif
#if MG_USE_IMAGE
    struct Image : Obj
    {
        Image(Obj parent, const mg_image_t& img) : Obj(mg_image_create(parent.handle(), &img)) {}
        Image& tint(Color c) { mg_image_set_tint(h_, c); return *this; }
#if MG_CFG_IMG_SCALE
        // Shows the image at a whole-number scale and resizes the object.
        Image& scale(uint8_t s) { mg_image_set_scale(h_, s); return *this; }
#endif
#if MG_CFG_IMG_NINE
        // Fills the object with a nine-slice. Resize the object freely.
        Image& nine(uint8_t left, uint8_t top, uint8_t right, uint8_t bottom)
        {
            mg_image_set_nine(h_, mg_insets_t{ left, top, right, bottom });
            return *this;
        }
#endif
    };
#endif
#if MG_USE_PANEL
    struct Panel : Obj
    {
        explicit Panel(Obj parent) : Obj(mg_panel_create(parent.handle())) {}
        Panel& color(Color c) { mg_panel_set_color(h_, c); return *this; }
#if MG_CFG_PANEL_NONE
        Panel& box(bool on) { mg_panel_set_box(h_, on); return *this; }
        bool box() const { return mg_panel_box(h_); }
#endif
    };
#endif
#if MG_USE_SEPARATOR
    struct Separator : Obj
    {
        explicit Separator(Obj parent) : Obj(mg_separator_create(parent.handle())) {}
    };
#endif
#if MG_USE_PROGRESS
    struct Progress : Obj
    {
        explicit Progress(Obj parent) : Obj(mg_progress_create(parent.handle())) {}
        Progress& value(int16_t percent) { mg_progress_set(h_, percent); return *this; }
        int16_t value() const { return mg_progress_value(h_); }
    };
#endif
#if MG_USE_SLIDER
    struct Slider : Obj
    {
        Slider(Obj parent, int16_t min, int16_t max) : Obj(mg_slider_create(parent.handle(), min, max)) {}
        Slider& value(int16_t v) { mg_slider_set(h_, v); return *this; }
        int16_t value() const { return mg_slider_value(h_); }
    };
#endif
#if MG_USE_TOGGLE
    struct Toggle : Obj
    {
        explicit Toggle(Obj parent) : Obj(mg_toggle_create(parent.handle())) {}
        Toggle& value(bool v) { mg_toggle_set(h_, v); return *this; }
        bool value() const { return mg_toggle_on(h_); }
    };
#endif
#if MG_USE_CHECKBOX
    struct Checkbox : Obj
    {
        Checkbox(Obj parent, const char* text) : Obj(mg_checkbox_create(parent.handle(), text)) {}
        Checkbox& value(bool v) { mg_checkbox_set(h_, v); return *this; }
        bool value() const { return mg_checkbox_checked(h_); }
        template <uint8_t N>
        Checkbox& animation(const mg_image_t (&frames)[N], uint16_t frame_ms)
        {
            mg_checkbox_set_animation(h_, frames, N, frame_ms);
            return *this;
        }
    };
#endif
#if MG_USE_RADIO
    struct Radio : Obj
    {
        Radio(Obj parent, const char* text, uint8_t group = 0) : Obj(mg_radio_create(parent.handle(), text, group)) {}
        Radio& select() { mg_radio_select(h_); return *this; }
        bool selected() const { return mg_radio_selected(h_); }
    };
#endif
#if MG_USE_TEXTFIELD
    struct TextField : Obj
    {
        TextField(Obj parent, uint16_t capacity) : Obj(mg_textfield_create(parent.handle(), capacity)) {}
        TextField& text(const char* t) { mg_textfield_set(h_, t); return *this; }
        const char* text() const { return mg_textfield_text(h_); }
    };
#endif
#if MG_USE_TEXTAREA
    struct TextArea : Obj
    {
        explicit TextArea(Obj parent, uint16_t capacity = 128)
            : Obj(mg_textarea_create(parent.handle(), capacity)) {}
        TextArea& text(const char* t) { mg_textarea_set(h_, t); return *this; }
        const char* text() const { return mg_textarea_text(h_); }
        TextArea& caret(uint16_t offset) { mg_textarea_set_caret(h_, offset); return *this; }
        uint16_t caret() const { return mg_textarea_caret(h_); }
        // The string isn't copied, so it must outlive the text area.
        TextArea& placeholder(const char* t) { mg_textarea_set_placeholder(h_, t); return *this; }
#if MG_CFG_TEXT_SPACING
        TextArea& spacing(int8_t letter, int8_t line = 0) { mg_textarea_set_spacing(h_, letter, line); return *this; }
#endif
    };
#endif
#if MG_USE_LISTBOX
    struct ListBox : Obj
    {
        explicit ListBox(Obj parent) : Obj(mg_listbox_create(parent.handle())) {}
        template <uint16_t N>
        ListBox& items(const char* const (&list)[N]) { mg_listbox_set_items(h_, list, N); return *this; }
        ListBox& select(int16_t i) { mg_listbox_select(h_, i); return *this; }
        int16_t selected() const { return mg_listbox_selected(h_); }
    };
#endif
#if MG_USE_COMBOBOX && MG_USE_LISTBOX
    struct ComboBox : Obj
    {
        explicit ComboBox(Obj parent) : Obj(mg_combobox_create(parent.handle())) {}
        template <uint16_t N>
        ComboBox& items(const char* const (&list)[N]) { mg_combobox_set_items(h_, list, N); return *this; }
        ComboBox& select(int16_t i) { mg_combobox_select(h_, i); return *this; }
        int16_t selected() const { return mg_combobox_selected(h_); }
    };
#endif
#if MG_USE_SCROLLBAR
    struct Scrollbar : Obj
    {
        explicit Scrollbar(Obj parent) : Obj(mg_scrollbar_create(parent.handle())) {}
        Scrollbar& range(int16_t total, int16_t page) { mg_scrollbar_set_range(h_, total, page); return *this; }
        Scrollbar& value(int16_t v) { mg_scrollbar_set(h_, v); return *this; }
        int16_t value() const { return mg_scrollbar_value(h_); }
    };
#endif
#if MG_USE_TOOLTIP
    struct Tooltip : Obj
    {
        Tooltip(Obj target, const char* text, uint16_t delay_ms = 500)
            : Obj(mg_tooltip_create(target.handle(), text, delay_ms)) {}
    };
#endif
#if MG_USE_GRID
    struct Grid : Obj
    {
        // The track arrays must outlive the grid. The grid fills its parent
        // until you call size().
        template <uint8_t R, uint8_t C>
        Grid(Obj parent, const int16_t (&rows)[R], const int16_t (&cols)[C])
            : Obj(mg_grid_create(parent.handle(), rows, R, cols, C)) {}
        Grid& gap(uint8_t g) { mg_grid_set_gap(h_, g); return *this; }
    };
#endif
#if MG_USE_FLEX
    struct Flex : Obj
    {
        // Lays out its children in a row or a column. It fills its parent until
        // you call size() or autosize().
        Flex(Obj parent, mg_flex_dir_t dir) : Obj(mg_flex_create(parent.handle(), dir)) {}
        Flex& gap(uint8_t g) { mg_flex_set_gap(h_, g); return *this; }
        Flex& padding(uint8_t p) { mg_flex_set_padding(h_, p); return *this; }
        Flex& justify(mg_flex_justify_t j) { mg_flex_set_justify(h_, j); return *this; }
        Flex& align(mg_flex_align_t a) { mg_flex_set_align(h_, a); return *this; }
#if MG_CFG_FLEX_WRAP
        Flex& wrap(bool w = true) { mg_flex_set_wrap(h_, w); return *this; }
#endif
#if MG_CFG_FLEX_AUTOSIZE
        Flex& autosize(bool a = true) { mg_flex_set_autosize(h_, a); return *this; }
#endif
        // Settings for a child of a flex container.
        static void item(Obj child, uint8_t grow, uint8_t margin = 0, uint8_t align = MG_FLEX_SELF_AUTO)
        {
            mg_flex_item(child.handle(), grow, margin, align);
        }
    };
#endif
#if MG_USE_ARC
    struct Arc : Obj
    {
        Arc(Obj parent, int16_t min, int16_t max) : Obj(mg_arc_create(parent.handle(), min, max)) {}
        Arc& value(int16_t v) { mg_arc_set(h_, v); return *this; }
        int16_t value() const { return mg_arc_value(h_); }
        Arc& angles(int16_t start, int16_t sweep) { mg_arc_set_angles(h_, start, sweep); return *this; }
        Arc& width(uint8_t w) { mg_arc_set_width(h_, w); return *this; }
        Arc& readonly(bool r = true) { mg_arc_set_readonly(h_, r); return *this; }
    };
#endif
#if MG_USE_SPINNER
    struct Spinner : Obj
    {
        explicit Spinner(Obj parent) : Obj(mg_spinner_create(parent.handle())) {}
        Spinner& period(uint16_t ms) { mg_spinner_set_period(h_, ms); return *this; }
    };
#endif
#if MG_USE_ROLLER
    struct Roller : Obj
    {
        explicit Roller(Obj parent) : Obj(mg_roller_create(parent.handle())) {}
        template <uint16_t N>
        Roller& items(const char* const (&list)[N]) { mg_roller_set_items(h_, list, N); return *this; }
        Roller& select(int16_t i) { mg_roller_select(h_, i); return *this; }
        int16_t selected() const { return mg_roller_selected(h_); }
    };
#endif
#if MG_USE_CHART
    struct Chart : Obj
    {
        Chart(Obj parent, uint16_t points, uint8_t series = 1) : Obj(mg_chart_create(parent.handle(), points, series)) {}
        Chart& type(mg_chart_type_t t) { mg_chart_set_type(h_, t); return *this; }
        Chart& range(int16_t min, int16_t max) { mg_chart_set_range(h_, min, max); return *this; }
        Chart& grid(uint8_t lines) { mg_chart_set_grid(h_, lines); return *this; }
        Chart& color(uint8_t series, Color c) { mg_chart_set_color(h_, series, c); return *this; }
        Chart& push(uint8_t series, int16_t v) { mg_chart_push(h_, series, v); return *this; }
        Chart& set(uint8_t series, uint16_t i, int16_t v) { mg_chart_set(h_, series, i, v); return *this; }
        int16_t value(uint8_t series, uint16_t i) const { return mg_chart_value(h_, series, i); }
    };
#endif
#if MG_USE_TABVIEW
    struct TabView : Obj
    {
        explicit TabView(Obj parent) : Obj(mg_tabview_create(parent.handle())) {}
        // Adds a tab and returns its page, which is where your widgets go.
        Obj add(const char* name) { return Obj(mg_tabview_add(h_, name)); }
        TabView& select(uint8_t i) { mg_tabview_select(h_, i); return *this; }
        int16_t selected() const { return mg_tabview_selected(h_); }
    };
#endif
#if MG_USE_KEYBOARD
    struct Keyboard : Obj
    {
        explicit Keyboard(Obj parent) : Obj(mg_keyboard_create(parent.handle())) {}
    };
#endif
#if MG_USE_SCROLLVIEW
    struct ScrollView : Obj
    {
        explicit ScrollView(Obj parent) : Obj(mg_scrollview_create(parent.handle())) {}
        ScrollView& offset(int16_t x, int16_t y) { mg_scrollview_set_offset(h_, x, y); return *this; }
#if MG_USE_SCROLLBAR
        ScrollView& bar(Obj scrollbar) { mg_scrollview_set_bar(h_, scrollbar.handle()); return *this; }
#endif
    };
#endif
}

#endif
