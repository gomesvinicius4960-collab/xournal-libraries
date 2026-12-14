#pragma once

#include <gtk/gtk.h>

class Control;
class EditSelection;

class SelectionProperties {
public:
    explicit SelectionProperties(Control& control);

    GtkWidget* getWidget() const { return panel; }
    void update(const EditSelection* selection);
    void setDiagramMode(bool enabled);

private:
    void apply(GtkWidget* changed);

    Control& control;
    GtkWidget* panel;
    GtkWidget* arrows;
    GtkColorChooser* ink;
    GtkSpinButton* width;
    GtkComboBox* pattern;
    GtkComboBox* texture;
    GtkRange* opacity;
    GtkComboBox* route;
    GtkComboBox* startTip;
    GtkComboBox* endTip;
    GtkWidget* advanced;
    GtkColorChooser* fill;
    GtkToggleButton* corners;
    GtkWidget* fillRow;
    GtkWidget* cornersRow;
    GtkWidget* quick;
    GtkWidget* widths;
    GtkWidget* patterns;
    GtkWidget* textures;
    bool refreshing = false;
    bool applying = false;
    bool paletteReady = false;
    bool draggingOpacity = false;
};
