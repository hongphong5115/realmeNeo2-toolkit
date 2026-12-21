package org.susfs.manager.ui.theme

import android.app.Activity
import android.os.Build
import androidx.compose.foundation.text.input.TextFieldState
import androidx.compose.foundation.text.input.setTextAndPlaceCursorAtEnd
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.dynamicDarkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.compositionLocalOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.snapshotFlow
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.TextRange
import androidx.core.view.WindowInsetsControllerCompat
import org.susfs.manager.data.UiMode
import top.yukonga.miuix.kmp.theme.ColorSchemeMode
import top.yukonga.miuix.kmp.theme.LocalContentColor
import top.yukonga.miuix.kmp.theme.MiuixTheme
import top.yukonga.miuix.kmp.theme.ThemeController

val LocalUiMode = compositionLocalOf { UiMode.Miuix }

@Composable
fun SuSFSThemeHost(
    uiMode: UiMode,
    content: @Composable () -> Unit,
) {
    val context = LocalContext.current
    LaunchedEffect(uiMode) {
        val window = (context as? Activity)?.window ?: return@LaunchedEffect
        WindowInsetsControllerCompat(window, window.decorView).apply {
            isAppearanceLightStatusBars = false
            isAppearanceLightNavigationBars = false
        }
    }

    val m3Scheme = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
        dynamicDarkColorScheme(context)
    } else {
        darkColorScheme()
    }

    val miuixController = remember {
        ThemeController(
            colorSchemeMode = ColorSchemeMode.Dark,
            isDark = true,
        )
    }

    CompositionLocalProvider(LocalUiMode provides uiMode) {
        MaterialTheme(colorScheme = m3Scheme) {
            MiuixTheme(controller = miuixController) {
                val pureBlackColors = MiuixTheme.colorScheme.copy(
                    background = Color.Black,
                    surface = Color.Black,
                )
                MiuixTheme(colors = pureBlackColors) {
                    CompositionLocalProvider(
                        LocalContentColor provides if (uiMode == UiMode.Miuix) {
                            MiuixTheme.colorScheme.onBackground
                        } else {
                            MaterialTheme.colorScheme.onBackground
                        }
                    ) {
                        content()
                    }
                }
            }
        }
    }
}

@Composable
fun rememberControlledTextFieldState(
    value: String,
    onValueChange: (String) -> Unit,
): TextFieldState {
    val field = remember { TextFieldState(value, TextRange.Zero) }
    val currentValue by rememberUpdatedState(value)
    val updateValue by rememberUpdatedState(onValueChange)
    LaunchedEffect(field) {
        var lastValue = value
        var lastText = value
        snapshotFlow { currentValue to field.text }.collect { (model, input) ->
            val modelChanged = model != lastValue
            lastValue = model
            if (modelChanged && model != lastText && !model.contentEquals(input)) {
                lastText = model
                field.setTextAndPlaceCursorAtEnd(model)
            } else if (!lastText.contentEquals(input)) {
                lastText = input.toString()
                if (lastText != model) updateValue(lastText)
            }
        }
    }
    return field
}
