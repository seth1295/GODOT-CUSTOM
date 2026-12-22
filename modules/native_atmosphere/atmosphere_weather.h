#pragma once

#include "core/io/resource.h"
#include "core/io/image.h"
#include "modules/noise/fastnoise_lite.h"
#include "scene/main/node.h"
#include "scene/resources/shader.h"

class AtmosphereWeather : public Resource {
    GDCLASS(AtmosphereWeather, Resource);

    int64_t seed = 49123;
    Ref<FastNoiseLite> noise;
    double latitude = -17.0;
    double longitude = 145.0;
    double utc = 1797890400.0;
    double elapsed = 0.0;
    double severity = 0.35;
    double target_severity = 0.35;
    bool tropical = true;
    double fog_bias = 0.0;
    double rain_scale = 1.0;
    Vector2 advection = Vector2();
    Callable terrain = Callable();
    Callable coast_provider = Callable();
protected:
    static void _bind_methods();

public:
    AtmosphereWeather();
    void configure_seed(int64_t p_seed);
    int64_t get_seed() const { return seed; }
    void set_latitude(double p_value) { latitude = p_value; }
    double get_latitude() const { return latitude; }
    void set_longitude(double p_value) { longitude = p_value; }
    double get_longitude() const { return longitude; }
    void set_utc(double p_value) { utc = p_value; }
    double get_utc() const { return utc; }
    void set_elapsed(double p_value) { elapsed = p_value; }
    double get_elapsed() const { return elapsed; }
    void set_severity(double p_value) { severity = p_value; }
    double get_severity() const { return severity; }
    void set_target_severity(double p_value) { target_severity = p_value; }
    double get_target_severity() const { return target_severity; }
    void set_tropical(bool p_value) { tropical = p_value; }
    bool get_tropical() const { return tropical; }
    void set_fog_bias(double p_value) { fog_bias = p_value; }
    double get_fog_bias() const { return fog_bias; }
    void set_rain_scale(double p_value) { rain_scale = p_value; }
    double get_rain_scale() const { return rain_scale; }
    void set_advection(Vector2 p_value) { advection = p_value; }
    Vector2 get_advection() const { return advection; }
    void set_terrain(Callable p_value) { terrain = p_value; }
    Callable get_terrain() const { return terrain; }
    void set_coast_provider(Callable p_value) { coast_provider = p_value; }
    Callable get_coast_provider() const { return coast_provider; }
    void advance(double p_seconds);
    double height_at(double p_x, double p_z) const;
    Dictionary celestial() const;
    Dictionary sample(Vector3 p_world, Dictionary p_cel = Dictionary()) const;

    Ref<Image> make_weather_map(Vector2 p_center, Vector2 p_span, int p_size) const;
    Dictionary shader_parameters(Vector3 p_eye, int p_quality, double p_flash) const;
    enum ShaderPass { PASS_SKY, PASS_CLOUD_DEPTH, PASS_TERRAIN };
    Ref<Shader> make_shader(ShaderPass p_pass) const;
};

// A single owner advances a shared weather resource on fixed physics ticks.
// Consumers that own their world clock should call advance() directly instead.
class AtmosphereClock : public Node {
    GDCLASS(AtmosphereClock, Node);
    Ref<AtmosphereWeather> weather;
    double time_scale = 1.0;
protected:
    static void _bind_methods();
    void _notification(int p_what);
public:
    AtmosphereClock();
    void set_weather(const Ref<AtmosphereWeather> &p_weather) { weather = p_weather; }
    Ref<AtmosphereWeather> get_weather() const { return weather; }
    void set_time_scale(double p_value) { time_scale = p_value; }
    double get_time_scale() const { return time_scale; }
};

VARIANT_ENUM_CAST(AtmosphereWeather::ShaderPass);
