# Weather Overview Plugin

This plugin displays current weather information and forecasts on your LED Matrix.

## Features

- A painted landscape under the real sky: sun, clouds, rain, snow, fog, storms, day, dusk and night
- Large current temperature, the conditions and the time
- A row of rotating details: sunrise and sunset, humidity and wind, high and low, and the indoor temperature
- Three forecast windows, each with its own small weather picture
- The last report stays up while the weather service cannot be reached (up to three hours)
- Customizable location, colours and effects

## Font Configuration

The large digits are drawn by the scene. The other text uses the BDF fonts installed with the plugin.

You can set a custom directory for fonts by using the environment variable:
```
WEATHER_FONT_DIRECTORY=/path/to/your/fonts
```

## Installation
1. Ensure the necessary fonts are available in the expected directory
2. Configure your location in the configuration file
3. If this plugin is not deleted from the plugins directory, install is automatic!
4. Restart the LED Matrix service
