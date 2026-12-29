#!/usr/bin/env python3
import sys
import xml.etree.ElementTree as ET


def check_gtk_interface(ui_file: str, root: ET.Element) -> bool:
    """Validate GTK4/Libadwaita GtkBuilder .ui interactive controls for accessible labels."""
    interactive_classes = {
        "GtkButton",
        "GtkToggleButton",
        "GtkMenuButton",
        "GtkSwitch",
    }
    missing = False
    for obj in root.findall(".//object"):
        cls = obj.get("class", "")
        if cls not in interactive_classes:
            continue
        obj_id = obj.get("id", "unnamed")
        direct_props = {p.get("name"): (p.text or "").strip() for p in obj.findall("property")}
        has_visible_label = bool(direct_props.get("label"))
        if not has_visible_label:
            # Check AdwButtonContent child label
            for child_label in obj.findall('./property[@name="child"]/object[@class="AdwButtonContent"]/property[@name="label"]'):
                if (child_label.text or "").strip():
                    has_visible_label = True
                    break
        has_tooltip = bool(direct_props.get("tooltip-text"))
        has_a11y_label = any(
            (p.text or "").strip()
            for p in obj.findall('./accessibility/property[@name="label"]')
        )
        if not (has_visible_label or has_tooltip or has_a11y_label):
            print(
                f"[{ui_file}] GTK widget '{obj_id}' (class {cls}) is missing a label, tooltip-text, or <accessibility> label."
            )
            missing = True
    return not missing


def check_qt_ui(ui_file: str, root: ET.Element) -> bool:
    interactive_classes = [
        "QPushButton",
        "QCheckBox",
        "QRadioButton",
        "QComboBox",
        "QLineEdit",
        "QSlider",
        "QSpinBox",
        "QToolButton",
    ]
    widgets = root.findall(".//widget")
    missing_accessibility = False

    for widget in widgets:
        w_class = widget.get("class", "")
        if w_class in interactive_classes:
            w_name = widget.get("name", "unnamed")
            has_acc_name = widget.find('.//property[@name="accessibleName"]') is not None
            has_acc_desc = widget.find('.//property[@name="accessibleDescription"]') is not None

            if not (has_acc_name or has_acc_desc):
                print(
                    f"[{ui_file}] Widget '{w_name}' (class {w_class}) is missing accessibleName or accessibleDescription."
                )
                missing_accessibility = True

    return not missing_accessibility


def check_accessibility(ui_file: str) -> bool:
    try:
        tree = ET.parse(ui_file)
        root = tree.getroot()
    except Exception as e:
        print(f"Error parsing {ui_file}: {e}")
        return False

    if root.tag == "interface":
        return check_gtk_interface(ui_file, root)
    return check_qt_ui(ui_file, root)


if __name__ == "__main__":
    if len(sys.argv) < 2:
        print("Usage: check_ui_accessibility.py <ui_file1> [ui_file2 ...]")
        sys.exit(0)

    all_passed = True
    for file in sys.argv[1:]:
        if file.endswith(".ui"):
            if not check_accessibility(file):
                all_passed = False

    if not all_passed:
        print("\nERROR: Accessibility check failed. Please add accessible labels to the widgets listed above.")
        # Keep non-fatal for legacy Qt .ui files; fail strictly for Star Studio GTK4 .ui files.
        if any("starstudio/" in f for f in sys.argv[1:]):
            sys.exit(1)
        print("WARNING: Treating as a warning during the legacy Qt transition period.")
        sys.exit(0)
    else:
        print("Accessibility check passed.")
        sys.exit(0)
