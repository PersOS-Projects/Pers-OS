# Only import the build defaults added by the selected profile.
if status is-interactive; and test -x /usr/bin/pers-performance
    for entry in (/usr/bin/pers-performance --build-env)
        set -l pair (string split -m 1 '=' -- "$entry")
        if test (count $pair) -eq 2; and not set -q $pair[1]
            set -gx $pair[1] "$pair[2]"
        end
    end
end
