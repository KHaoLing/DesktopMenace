#pragma once
#include "navigation.h"
#include "live_rig.h"
// Screen angle is represented in floating-point turns of 1/16 revolution.
// One source of truth for both rendering and movement; no direction snapping.
struct SteerResult {float heading,speed,step;bool turning;};
static inline SteerResult steer(float current,float desired,float speed,float cap,float remain,float dt){
 float error=magnitude(angleDelta16(current,desired));
 float rate=mx(34.f,mn(52.f,30.f+error*3.5f));
 float delta=angleDelta16(current,desired);float h=live::wrap(current+mx(-rate*dt,mn(rate*dt,delta)));
 float rest=magnitude(angleDelta16(h,desired));
 // Up to 45deg residual is allowed with smooth speed taper; do not translate sideways.
 float align=mx(0.f,mn(1.f,(2.f-rest)/1.65f));align=align*align*(3.f-2.f*align);
 float target=mn(cap,__builtin_sqrtf(2.f*2400.f*remain))*align;
 float v=approachSpeed(speed,target,dt);
 // Limit displacement immediately on sharp turns, without a hard reset at a discrete angle.
 float move=mn(v,target);return {h,v,mn(remain,move*dt),rest>.35f};
}
static inline float continuousStride(float h,bool run){float a=h*live::PI/8;float x=live::cosf(a),y=live::sinf(a);float proj=1/live::sqrtf(x*x+4*y*y);return mn(run?80.f:36.f,(run?72.f:42.f)*proj);}
// Intentional rotation is not an obstacle. A genuinely blocked route still times out.
static inline float blockDuration(float previous,float moved,float intended,bool noRoute,float dt){if(noRoute||(intended>=.5f&&moved<intended*.2f))return previous+dt;return 0.f;}
