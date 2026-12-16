# Package roots included on the live image and retained according to the
# installation choices. Pacman keeps dependencies needed by other packages.
declare -Ar desktop_packages=(
    [plasma]='plasma-meta konsole'
    [cosmic]='cosmic-session cosmic-settings konsole'
    [gnome]='konsole gnome-shell gnome-control-center nautilus xdg-desktop-portal-gnome'
    [hyprland]='hyprland uwsm alacritty dolphin xorg-xwayland mesa hyprlauncher hyprpaper hyprlock xdg-desktop-portal-hyprland'
    [xfce]='adwaita-cursors adw-gtk-theme konsole xfce4-terminal xfce4-session xfce4-settings xfdesktop xfwm4 xfce4-panel thunar xfce4-appfinder xfce4-power-manager xfce4-notifyd tumbler xorg-xrandr labwc xdg-desktop-portal-gtk'
)
declare -Ar login_packages=(
    [sddm]='sddm'
    [plasmalogin]='plasma-login-manager'
    [gdm]='gdm'
    [cosmic-greeter]='cosmic-greeter'
)
