#include "atmosphere_weather.h"
#include "atmosphere_shader_sources.h"
#include "core/config/engine.h"
#include "core/math/math_funcs.h"
#include "core/object/class_db.h"
#include <algorithm>
#include <cmath>

void AtmosphereWeather::_bind_methods() {
    ClassDB::bind_method(D_METHOD("configure_seed", "seed"), &AtmosphereWeather::configure_seed);
    ClassDB::bind_method(D_METHOD("get_seed"), &AtmosphereWeather::get_seed);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "seed"), "configure_seed", "get_seed");
    ClassDB::bind_method(D_METHOD("set_latitude", "value"), &AtmosphereWeather::set_latitude);
    ClassDB::bind_method(D_METHOD("get_latitude"), &AtmosphereWeather::get_latitude);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "latitude", PROPERTY_HINT_RANGE, "-90,90,0.05"), "set_latitude", "get_latitude");
    ClassDB::bind_method(D_METHOD("set_longitude", "value"), &AtmosphereWeather::set_longitude);
    ClassDB::bind_method(D_METHOD("get_longitude"), &AtmosphereWeather::get_longitude);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "longitude", PROPERTY_HINT_RANGE, "-180,180,0.05"), "set_longitude", "get_longitude");
    ClassDB::bind_method(D_METHOD("set_utc", "value"), &AtmosphereWeather::set_utc);
    ClassDB::bind_method(D_METHOD("get_utc"), &AtmosphereWeather::get_utc);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "utc"), "set_utc", "get_utc");
    ClassDB::bind_method(D_METHOD("set_elapsed", "value"), &AtmosphereWeather::set_elapsed);
    ClassDB::bind_method(D_METHOD("get_elapsed"), &AtmosphereWeather::get_elapsed);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "elapsed"), "set_elapsed", "get_elapsed");
    ClassDB::bind_method(D_METHOD("set_severity", "value"), &AtmosphereWeather::set_severity);
    ClassDB::bind_method(D_METHOD("get_severity"), &AtmosphereWeather::get_severity);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "severity", PROPERTY_HINT_RANGE, "0,1,0.001"), "set_severity", "get_severity");
    ClassDB::bind_method(D_METHOD("set_target_severity", "value"), &AtmosphereWeather::set_target_severity);
    ClassDB::bind_method(D_METHOD("get_target_severity"), &AtmosphereWeather::get_target_severity);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "target_severity", PROPERTY_HINT_RANGE, "0,1,0.001"), "set_target_severity", "get_target_severity");
    ClassDB::bind_method(D_METHOD("set_tropical", "value"), &AtmosphereWeather::set_tropical);
    ClassDB::bind_method(D_METHOD("get_tropical"), &AtmosphereWeather::get_tropical);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "tropical"), "set_tropical", "get_tropical");
    ClassDB::bind_method(D_METHOD("set_fog_bias", "value"), &AtmosphereWeather::set_fog_bias);
    ClassDB::bind_method(D_METHOD("get_fog_bias"), &AtmosphereWeather::get_fog_bias);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "fog_bias", PROPERTY_HINT_RANGE, "0,1,0.001"), "set_fog_bias", "get_fog_bias");
    ClassDB::bind_method(D_METHOD("set_rain_scale", "value"), &AtmosphereWeather::set_rain_scale);
    ClassDB::bind_method(D_METHOD("get_rain_scale"), &AtmosphereWeather::get_rain_scale);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "rain_scale", PROPERTY_HINT_RANGE, "0,10,0.01,or_greater"), "set_rain_scale", "get_rain_scale");
    ClassDB::bind_method(D_METHOD("set_advection", "value"), &AtmosphereWeather::set_advection);
    ClassDB::bind_method(D_METHOD("get_advection"), &AtmosphereWeather::get_advection);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "advection"), "set_advection", "get_advection");
    ClassDB::bind_method(D_METHOD("set_terrain", "value"), &AtmosphereWeather::set_terrain);
    ClassDB::bind_method(D_METHOD("get_terrain"), &AtmosphereWeather::get_terrain);
    ADD_PROPERTY(PropertyInfo(Variant::CALLABLE, "terrain", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_NONE), "set_terrain", "get_terrain");
    ClassDB::bind_method(D_METHOD("set_coast_provider", "value"), &AtmosphereWeather::set_coast_provider);
    ClassDB::bind_method(D_METHOD("get_coast_provider"), &AtmosphereWeather::get_coast_provider);
    ADD_PROPERTY(PropertyInfo(Variant::CALLABLE, "coast_provider", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_NONE), "set_coast_provider", "get_coast_provider");
    ClassDB::bind_method(D_METHOD("advance", "seconds"), &AtmosphereWeather::advance);
    ClassDB::bind_method(D_METHOD("height_at", "x", "z"), &AtmosphereWeather::height_at);
    ClassDB::bind_method(D_METHOD("celestial"), &AtmosphereWeather::celestial);
    ClassDB::bind_method(D_METHOD("sample", "world", "celestial_state"), &AtmosphereWeather::sample, DEFVAL(Dictionary()));
    ClassDB::bind_method(D_METHOD("make_shader", "pass"), &AtmosphereWeather::make_shader);
    ClassDB::bind_method(D_METHOD("make_weather_map", "center_xz", "span_m", "size"), &AtmosphereWeather::make_weather_map);
    ClassDB::bind_method(D_METHOD("shader_parameters", "eye", "quality", "lightning_flash"), &AtmosphereWeather::shader_parameters, DEFVAL(0.0));
    BIND_ENUM_CONSTANT(PASS_SKY);
    BIND_ENUM_CONSTANT(PASS_CLOUD_DEPTH);
    BIND_ENUM_CONSTANT(PASS_TERRAIN);
}
AtmosphereWeather::AtmosphereWeather() {
    noise.instantiate();
    configure_seed(seed);
}
void AtmosphereWeather::configure_seed(int64_t p_seed) {
    seed = p_seed;
    noise->set_seed(static_cast<int>(seed));
    noise->set_frequency(0.00025);
    noise->set_fractal_octaves(3);
}
void AtmosphereWeather::advance(double p_seconds) {
    if (p_seconds < 0.0) { return; }
    const double new_severity = Math::lerp(severity, target_severity, 1.0 - std::exp(-p_seconds / 300.0));
    const double heading = 0.5 + 0.5 * std::sin((elapsed + p_seconds * 0.5) / 17000.0 + double(seed % 71));
    advection += Vector2(std::cos(heading), std::sin(heading)) * (3.0 + 12.0 * (severity + new_severity) * 0.5) * p_seconds;
    utc += p_seconds;
    elapsed += p_seconds;
    severity = new_severity;
}
double AtmosphereWeather::height_at(double p_x, double p_z) const {
    return terrain.is_valid() ? double(terrain.call(p_x, p_z)) : 0.0;
}
Dictionary AtmosphereWeather::celestial() const {
    using std::sin; using std::cos; using std::tan; using std::asin; using std::atan2;
    auto angle = [](double d) { return Math::deg_to_rad(Math::fposmod(d, 360.0)); };
    const double days = utc / 86400.0 - 10957.5;
    const double g = angle(357.529 + 0.98560028 * days);
    const double l = angle(280.459 + 0.98564736 * days + 1.915 * sin(g) + 0.020 * sin(2.0 * g));
    const double ob = Math::deg_to_rad(23.439 - 0.00000036 * days);
    const double ra = atan2(cos(ob) * sin(l), cos(l)), dec = asin(sin(ob) * sin(l));
    const double lst = angle(280.46061837 + 360.98564736629 * days + longitude);
    const double lat = Math::deg_to_rad(latitude);
    auto local = [lat](double declination, double hour) {
        return Vector3(-cos(declination)*sin(hour), sin(lat)*sin(declination)+cos(lat)*cos(declination)*cos(hour),
                       -(cos(lat)*sin(declination)-sin(lat)*cos(declination)*cos(hour))).normalized();
    };
    const Vector3 sun = local(dec, lst-ra);
    const double lm = angle(218.316 + 13.176396*days + 6.289*sin(angle(134.963 + 13.064993*days)));
    const double bm = Math::deg_to_rad(5.128*sin(angle(93.272 + 13.229350*days)));
    const double mr = atan2(sin(lm)*cos(ob)-tan(bm)*sin(ob),cos(lm));
    const double md = asin(sin(bm)*cos(ob)+cos(bm)*sin(ob)*sin(lm));
    const Vector3 moon = local(md, lst-mr);
    Dictionary d;
    d["sun_direction"] = sun; d["moon_direction"] = moon;
    d["moon_fraction"] = 0.5*(1.0-sun.dot(moon));
    d["solar_elevation_deg"] = Math::rad_to_deg(asin(double(sun.y)));
    d["solar_azimuth_deg"] = Math::fposmod(Math::rad_to_deg(atan2(double(sun.x),-double(sun.z))),360.0);
    d["day_length_h"] = 24.0*std::acos(std::clamp(-tan(lat)*tan(dec),-1.0,1.0))/Math::PI;
    d["season"] = sin(l)*((latitude>0)-(latitude<0)); d["utc_unix_s"] = utc;
    return d;
}
Dictionary AtmosphereWeather::sample(Vector3 p_world, Dictionary p_cel) const {
    using std::exp; using std::max; using std::min; using std::clamp; using Math::smoothstep;
    if (p_cel.is_empty()) { p_cel = celestial(); }
    const double x=p_world.x, z=p_world.z, ground=height_at(x,z), alt=max(double(p_world.y),ground);
    const Vector3 sun=p_cel["sun_direction"];
    const double day=max(0.0,double(sun.y)), s=severity;
    const double heading=0.5+0.5*std::sin(elapsed/17000.0+double(seed%71));
    Vector2 mean=Vector2(std::cos(heading),std::sin(heading))*(3.0+19.0*s);
    const Vector2 up=mean.normalized();
    const Vector2 slope=Vector2(height_at(x+100,z)-height_at(x-100,z),height_at(x,z+100)-height_at(x,z-100))/200.0;
    const Vector2 fallback=-Vector2(x,z).normalized();
    const Vector3 coast_data=coast_provider.is_valid()?Vector3(coast_provider.call(x,z)):Vector3(fallback.x,ground*20.0,fallback.y);
    const double coast=exp(-std::abs(double(coast_data.y))/2500.0), marine=ground<0?1.0:coast;
    mean+=Vector2(coast_data.x,coast_data.z).normalized()*coast*4.0*(2.0*day-0.5);
    const double lift=max(0.0,double(slope.dot(up))), shadow=max(0.0,-double(slope.dot(up)));
    const double above=max(0.0,alt-ground);
    mean*=exp(-2.0*shadow*exp(-above/300.0))*(1.0+0.12*std::log(1.0+above/100.0));
    const Vector2 adv=Vector2(x,z)-advection;
    const double n=noise->get_noise_2d(adv.x,adv.y);
    const double front=0.5+0.5*std::sin((adv.x*0.8+adv.y*0.6)/4400.0+double(seed%13));
    const double season=p_cel["season"];
    const double temp=(tropical?26.0:13.0)+season*(tropical?2.0:9.0)+(day-0.35)*Math::lerp(7.0,2.0,marine)-0.0065*alt-3.0*s;
    const double humidity=clamp(0.43+0.26*marine+0.34*s+0.22*n+0.12*front+0.35*lift-0.22*shadow+0.00012*min(alt,1500.0)-0.00012*max(0.0,alt-2200.0),0.08,1.0);
    const double pressure=(1016.0-28.0*s-6.0*front+3.0*n)*exp(-9.80665*alt/(287.05*(temp+273.15)));
    const double cloud=clamp((humidity-0.70)*0.95+0.92*s+0.20*n-0.10,0.0,1.0);
    double rain=max(0.0,cloud-0.55)*max(0.0,humidity-0.72)*280.0*smoothstep(0.40,0.95,s)*(1.0+2.0*lift)*rain_scale;
    rain*=1.0-smoothstep(2200.0+2600.0*s,3300.0+2600.0*s,alt);
    const double near_ground=exp(-above/180.0);
    const double valley=near_ground*max(0.0,0.35-day)*humidity*1.6;
    const double mountain=smoothstep(500.0,1200.0,ground)*near_ground*smoothstep(0.82,1.0,humidity)*0.7;
    const double fog=clamp(max(0.0,humidity-0.90)*5.0*near_ground+valley+mountain+rain/170.0+fog_bias,0.0,1.0);
    const Vector2 gust=mean.normalized()*(1.0+8.0*s)*noise->get_noise_3d(x,z,elapsed*250.0)*2.0;
    Dictionary result;
    result["temperature_c"]=temp; result["relative_humidity"]=humidity; result["pressure_hpa"]=pressure;
    result["wind_mps"]=Vector3(mean.x,lift*mean.length()*0.25,mean.y); result["gust_mps"]=Vector3(gust.x,0,gust.y);
    result["turbulence_mps"]=double(gust.length()); result["rain_mm_h"]=rain; result["cloud_coverage"]=cloud;
    result["visibility_m"]=max(120.0,95000.0*exp(-5.0*fog-rain/22.0)); result["fog"]=fog;
    result["solar_irradiance_w_m2"]=1361.0*day*exp(-0.15/max(day,0.03))*(1.0-0.8*cloud);
    result["season"]=season; result["utc_unix_s"]=utc;
    return result;
}
Ref<Image> AtmosphereWeather::make_weather_map(Vector2 p_center, Vector2 p_span, int p_size) const {
    ERR_FAIL_COND_V(p_size < 2 || p_size > Image::MAX_WIDTH, Ref<Image>());
    Ref<Image> image = Image::create_empty(p_size, p_size, false, Image::FORMAT_RGBA8);
    ERR_FAIL_COND_V(image.is_null() || image->is_empty(), Ref<Image>());
    const Dictionary cel = celestial();
    for (int j = 0; j < p_size; j++) {
        for (int i = 0; i < p_size; i++) {
            const double x = p_center.x + (double(i) / (p_size - 1) - 0.5) * p_span.x;
            const double z = p_center.y + (double(j) / (p_size - 1) - 0.5) * p_span.y;
            const Dictionary w = sample(Vector3(x, height_at(x, z), z), cel);
            image->set_pixel(i, j, Color(double(w["cloud_coverage"]), std::clamp(double(w["rain_mm_h"]) / 100.0, 0.0, 1.0), double(w["relative_humidity"]), 1.0));
        }
    }
    return image;
}
Dictionary AtmosphereWeather::shader_parameters(Vector3 p_eye, int p_quality, double p_flash) const {
    const Dictionary cel = celestial();
    const Dictionary w = sample(p_eye, cel);
    const Vector3 wind = w["wind_mps"];
    Dictionary p;
    p["sun_dir"] = cel["sun_direction"]; p["moon_dir"] = cel["moon_direction"]; p["moon_fraction"] = cel["moon_fraction"];
    p["eye_world"] = p_eye; p["aerosol"] = 1.0 + double(w["relative_humidity"])*1.5; p["weather_time"] = elapsed;
    p["wind"] = Vector2(wind.x,wind.z); p["wind_offset"] = advection; p["storm"] = severity;
    p["quality"] = std::clamp(p_quality, 0, 2); p["lightning_flash"] = p_flash;
    return p;
}

Ref<Shader> AtmosphereWeather::make_shader(ShaderPass p_pass) const {
    Ref<Shader> shader;
    ERR_FAIL_INDEX_V(int(p_pass), 3, shader);
    shader.instantiate();
    shader->set_code(atmosphere_shader_source(p_pass));
    return shader;
}
AtmosphereClock::AtmosphereClock() { set_physics_process_internal(true); }
void AtmosphereClock::_notification(int p_what) {
    if (p_what == NOTIFICATION_INTERNAL_PHYSICS_PROCESS && weather.is_valid() && !Engine::get_singleton()->is_editor_hint()) {
        weather->advance(get_physics_process_delta_time() * time_scale);
    }
}
void AtmosphereClock::_bind_methods() {
    ClassDB::bind_method(D_METHOD("set_weather","resource"), &AtmosphereClock::set_weather);
    ClassDB::bind_method(D_METHOD("get_weather"), &AtmosphereClock::get_weather);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "weather", PROPERTY_HINT_RESOURCE_TYPE, "AtmosphereWeather"), "set_weather", "get_weather");
    ClassDB::bind_method(D_METHOD("set_time_scale","scale"), &AtmosphereClock::set_time_scale);
    ClassDB::bind_method(D_METHOD("get_time_scale"), &AtmosphereClock::get_time_scale);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT,"time_scale", PROPERTY_HINT_RANGE, "0,120,0.1,or_greater"), "set_time_scale", "get_time_scale");
}
