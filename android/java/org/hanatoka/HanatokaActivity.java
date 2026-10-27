package org.hanatoka;

import org.libsdl.app.SDLActivity;

// The game's activity: SDL is built into the game's libmain.so, so that is the only library to load
public class HanatokaActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "main" };
    }
}
