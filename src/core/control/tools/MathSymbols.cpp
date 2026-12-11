#include "MathSymbols.h"

#include <iterator>
#include <sstream>

#include "util/i18n.h"

namespace {

constexpr struct {
    const char* label;
    const char* symbols;
} CATEGORIES[] = {
        {N_("Sets and logic"), "∈ ∉ ⊂ ⊆ ⊊ ⊄ ⊃ ⊇ ⊋ ⊅ ∩ ∪ ∖ △ ⊕ ∅ ℘ ∧ ∨ ¬ ⇒ ⇔ ∴ ∵ ∀ ∃ ∄ ℕ ℤ ℚ ℝ ℂ"},
        {N_("Calculus and series"), "∂ ∇ ∫ ∬ ∭ ∮ ∑ ∏ ∞ √ ′ ″ Δ"},
        {N_("Greek alphabet"), "α β γ δ ε ζ η θ ι κ λ μ ν ξ ο π ρ σ τ υ φ χ ψ ω Γ Δ Θ Λ Ξ Π Σ Φ Ψ Ω"},
        {N_("Relations and operators"), "≤ ≥ ≠ ≈ ≡ ∼ ∝ → ↦ ↑ ± − × ÷ · ∘ ⊗ ⋆ † ℏ ℵ □ ■ ∣ ‖ ℜ ℑ"},
        {N_("Superscripts and subscripts"), "⁰ ¹ ² ³ ⁴ ⁵ ⁶ ⁷ ⁸ ⁹ ⁿ ₀ ₁ ₂ ₃ ₄ ₅ ₆ ₇ ₈ ₉ ₙ"},
};

constexpr struct {
    const char* label;
    const char* source;
} TEMPLATES[] = {
        {N_("Fraction"), R"(\frac{a}{b})"},
        {N_("Set and quantifier"), R"(\forall x \in \mathbb{R},\quad x^2 \geq 0)"},
        {N_("Partial derivative"), R"(\frac{\partial f}{\partial x})"},
        {N_("Definite integral"), R"(\int_a^b f(x)\,dx = F(b)-F(a))"},
        {N_("Double integral"), R"(\iint_D f(x,y)\,dA)"},
        {N_("Gaussian integral"), R"(\int_{-\infty}^{\infty} e^{-x^2}\,dx = \sqrt{\pi})"},
        {N_("Limit"), R"(\lim_{x\to a^+} f(x))"},
        {N_("Series"), R"(\sum_{n=1}^{\infty} a_n)"},
        {N_("Product"), R"(\prod_{n=1}^N a_n)"},
        {N_("Matrix"), R"(\mathbf{A} = \begin{pmatrix} a & b \\ c & d \end{pmatrix})"},
        {N_("Column vector"), R"(\mathbf{v} = \begin{bmatrix} x \\ y \\ z \end{bmatrix})"},
        {N_("Linear transformation"), R"(T: V \to W,\quad \ker(T),\quad \operatorname{im}(T))"},
        {N_("Trigonometric identity"), R"(\sin^2 x+\cos^2 x=1)"},
        {N_("Euler's identity"), R"(e^{i\pi}+1=0)"},
        {N_("Algorithmic complexity"), R"(O(n \log n))"},
        {N_("Boolean expression"), R"((a \cdot b)+c)"},
        {N_("Congruence"), R"(a \equiv b \pmod{m})"},
        {N_("Normal distribution"), R"(X \sim \mathcal{N}(\mu,\sigma^2))"},
        {N_("Stokes' theorem"), R"(\oint_C \mathbf{F}\cdot d\mathbf{r}=\iint_S (\nabla\times\mathbf{F})\cdot d\mathbf{S})"},
        {N_("Taylor series"), R"(f(x)=\sum_{n=0}^{\infty}\frac{f^{(n)}(a)}{n!}(x-a)^n)"},
        {N_("Maxwell's equation"), R"(\nabla\cdot\mathbf{E}=\frac{\rho}{\varepsilon_0})"},
        {N_("Fourier transform"), R"(\mathcal{F}\{f(t)\}=\int_{-\infty}^{\infty} f(t)e^{-i\omega t}\,dt)"},
        {N_("Schrödinger equation"), R"(i\hbar\frac{\partial\psi}{\partial t}=-\frac{\hbar^2}{2m}\nabla^2\psi+V\psi)"},
};

struct Palette {
    GtkGrid* symbols;
    GtkEntry* input;
};

void populateSymbols(GtkComboBox* box, Palette* palette) {
    auto* grid = GTK_WIDGET(palette->symbols);
    gtk_container_foreach(GTK_CONTAINER(grid), +[](GtkWidget* child, gpointer) { gtk_widget_destroy(child); }, nullptr);
    const int category = gtk_combo_box_get_active(box);
    if (category < 0) {
        return;
    }
    std::istringstream entries(CATEGORIES[category].symbols);
    std::string symbol;
    for (int n = 0; entries >> symbol; ++n) {
        auto* button = gtk_button_new_with_label(symbol.c_str());
        gtk_grid_attach(palette->symbols, button, n % 8, n / 8, 1, 1);
        g_signal_connect(button, "clicked", G_CALLBACK(+[](GtkButton* button, GtkEntry* input) {
                             auto* editable = GTK_EDITABLE(input);
                             gtk_editable_delete_selection(editable);
                             int cursor = gtk_editable_get_position(editable);
                             gtk_editable_insert_text(editable, gtk_button_get_label(button), -1, &cursor);
                             gtk_editable_set_position(editable, cursor);
                         }), palette->input);
    }
    gtk_widget_show_all(grid);
}
}  // namespace

auto xoj::text::chooseMathInput(GtkWindow* parent) -> std::optional<MathInput> {
    enum { OPEN_LATEX = 1 };
    auto* dialog = GTK_DIALOG(gtk_dialog_new_with_buttons(_("Mathematical Symbols"), parent, GTK_DIALOG_MODAL,
                                                         _("_Cancel"), GTK_RESPONSE_CANCEL,
                                                         _("Open LaTeX Template"), OPEN_LATEX,
                                                         _("_Insert"), GTK_RESPONSE_ACCEPT, nullptr));
    auto* box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 8));
    gtk_container_set_border_width(GTK_CONTAINER(box), 12);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(dialog)), GTK_WIDGET(box), true, true, 0);

    auto* category = GTK_COMBO_BOX_TEXT(gtk_combo_box_text_new());
    for (const auto& item: CATEGORIES) {
        gtk_combo_box_text_append_text(category, _(item.label));
    }
    gtk_box_pack_start(box, GTK_WIDGET(category), false, false, 0);

    auto* symbols = GTK_GRID(gtk_grid_new());
    gtk_grid_set_row_spacing(symbols, 4);
    gtk_grid_set_column_spacing(symbols, 4);
    gtk_grid_set_column_homogeneous(symbols, true);
    gtk_box_pack_start(box, GTK_WIDGET(symbols), false, false, 0);

    auto* entry = GTK_ENTRY(gtk_entry_new());
    gtk_entry_set_placeholder_text(entry, _("Choose symbols or enter a mathematical expression"));
    gtk_entry_set_activates_default(entry, true);
    gtk_box_pack_start(box, GTK_WIDGET(entry), false, false, 0);
    Palette palette{symbols, entry};
    g_signal_connect(category, "changed", G_CALLBACK(populateSymbols), &palette);
    gtk_combo_box_set_active(GTK_COMBO_BOX(category), 0);

    auto* label = gtk_label_new(_("LaTeX template"));
    gtk_widget_set_halign(label, GTK_ALIGN_START);
    gtk_box_pack_start(box, label, false, false, 0);
    auto* templates = GTK_COMBO_BOX_TEXT(gtk_combo_box_text_new());
    for (const auto& item: TEMPLATES) {
        gtk_combo_box_text_append_text(templates, _(item.label));
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(templates), 0);
    gtk_box_pack_start(box, GTK_WIDGET(templates), false, false, 0);

    gtk_dialog_set_default_response(dialog, GTK_RESPONSE_ACCEPT);
    gtk_dialog_set_response_sensitive(dialog, GTK_RESPONSE_ACCEPT, false);
    g_signal_connect(entry, "changed", G_CALLBACK(+[](GtkEntry* input, GtkDialog* dialog) {
                         gtk_dialog_set_response_sensitive(dialog, GTK_RESPONSE_ACCEPT,
                                                           gtk_entry_get_text_length(input) != 0);
                     }), dialog);
    gtk_widget_show_all(GTK_WIDGET(box));
    gtk_widget_grab_focus(GTK_WIDGET(entry));

    std::optional<MathInput> result;
    const int response = gtk_dialog_run(dialog);
    if (response == GTK_RESPONSE_ACCEPT) {
        result = MathInput{gtk_entry_get_text(entry), false};
    } else if (response == OPEN_LATEX) {
        const int selected = gtk_combo_box_get_active(GTK_COMBO_BOX(templates));
        if (selected >= 0) {
            result = MathInput{TEMPLATES[selected].source, true};
        }
    }
    gtk_widget_destroy(GTK_WIDGET(dialog));
    return result;
}
