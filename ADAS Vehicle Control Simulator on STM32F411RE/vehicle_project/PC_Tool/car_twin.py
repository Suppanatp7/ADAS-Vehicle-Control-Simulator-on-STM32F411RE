"""
3D Digital Twin ของรถจำลองบน STM32F411 (Ursina + pyserial)

ติดตั้ง:   pip install ursina pyserial
รันจริง:   python car_twin.py --port COM5
ทดสอบ:    python car_twin.py --demo          (ไม่ต้องต่อบอร์ด)

เฟรมจากบอร์ด (ทุก 100ms):
  $V,engine,gear,speed,dist,adas,brake,batt_permille,batt_low,batt_crit
"""
import argparse
import math
import threading
import time

from ursina import *

SAFE_DIST = 64          # ต้องตรงกับ SAFE_DISTANCE_THRESHOLD_UNITS ในเฟิร์มแวร์
GEARS = "PRND"

# ---------------------------------------------------------------- state
state = dict(engine=0, gear=0, speed=0, dist=100, adas=0,
             brake=0, batt=1000, low=0, crit=0, link=False, last=0.0,
             msg="starting", rx=0, last_raw="")
lock = threading.Lock()


import re
_TXT = re.compile(r"BATT:\s*(\d+)%.*?ENGINE:\s*(ON|OFF).*?GEAR:\s*([PRND]).*?"
                  r"SPD:\s*(\d+).*?DIST:\s*(\d+)")


def parse_text_frame(line: str):
    m = _TXT.search(line)
    if not m:
        return
    batt_pct, eng, gear, spd, dist = m.groups()
    with lock:
        state.update(engine=1 if eng == "ON" else 0,
                     gear="PRND".index(gear), speed=int(spd), dist=int(dist),
                     adas=int("ADAS: BRAKING" in line), brake=0,
                     batt=int(batt_pct) * 10,
                     low=int("BATTERY: LOW" in line),
                     crit=int("BATTERY: CRITICAL" in line),
                     link=True, last=time.time())


RAW = False
ser = None            # shared serial handle (set by serial_thread)
demo_reset = False    # demo mode: simulate the 'R' command
demo_gear = 3         # demo mode: 3 = D, 1 = R (กด G เพื่อสลับ)


def parse_line(line: str):
    if RAW:
        print("RX:", repr(line))
    if "BATT:" in line:            # เฟรมข้อความแบบเดิมของเฟิร์มแวร์
        parse_text_frame(line)
        return
    p = line.strip().split(",")
    if len(p) != 10 or p[0] != "$V":
        return
    try:
        v = [int(x) for x in p[1:]]
    except ValueError:
        return
    with lock:
        state.update(engine=v[0], gear=v[1], speed=v[2], dist=v[3], adas=v[4],
                     brake=v[5], batt=v[6], low=v[7], crit=v[8],
                     link=True, last=time.time())


def serial_thread(port, baud):
    import serial
    while True:
        try:
            with serial.Serial(port, baud, timeout=1) as s:
                global ser
                ser = s
                with lock:
                    state["msg"] = f"{port} opened, waiting data"
                print(f"opened {port}")
                while True:
                    raw = s.readline()
                    if raw:
                        txt = raw.decode(errors="ignore")
                        with lock:
                            state["rx"] += 1
                            state["last_raw"] = txt.strip()[-40:]
                        parse_line(txt)
        except Exception as e:
            print("serial error:", e, "- retry in 2s")
            ser = None
            with lock:
                state["link"] = False
                state["msg"] = f"ERROR {e}"[:60]
            time.sleep(2)


def demo_thread():
    """สร้างข้อมูลปลอมหน้าตาเหมือนบอร์ด ไว้ทดสอบฝั่ง 3D"""
    t0, spd, batt = time.time(), 0, 1000
    while True:
        global demo_reset
        if demo_reset:
            batt, demo_reset = 1000, False
        t = time.time() - t0
        dist = int(60 + 40 * math.sin(t / 4))
        adas = 1 if dist < SAFE_DIST else 0
        target = 0 if adas else int(100 + 80 * math.sin(t / 6))
        spd += max(-15, min(4, target - spd))
        batt = max(0, batt - 1) if int(t * 10) % 6 == 0 else batt
        parse_line(f"$V,1,{demo_gear},{spd},{dist},{adas},0,{batt},{int(batt<=200)},{int(batt<=50)}")
        time.sleep(0.1)


# ---------------------------------------------------------------- scene
app = Ursina(title="STM32 Car Digital Twin", borderless=False)
window.color = color.hex('#78aadc')
sun = DirectionalLight(); sun.look_at(Vec3(1, -1, 1))
AmbientLight(color=color.hex('#808080'))

ROAD_LEN = 120
ROAD_MIN = -50
Entity(model="cube", color=color.dark_gray, scale=(10, 0.1, 400), position=(0, 0, 0))
Entity(model="cube", color=color.green, scale=(80, 0.05, 400), position=(0, -0.05, 0))
stripes = [Entity(model="cube", color=color.white, scale=(0.3, 0.12, 3),
                  position=(0, 0.02, ROAD_MIN + i * 8)) for i in range(ROAD_LEN // 8)]

car = Entity()
Entity(parent=car, model="cube", color=color.azure, scale=(2, 0.7, 4.2), y=0.7)
Entity(parent=car, model="cube", color=color.hex('#283c5a'), scale=(1.7, 0.6, 2), y=1.3, z=-0.2)
for x in (-1, 1):
    for z in (-1.4, 1.4):
        Entity(parent=car, model="cube", color=color.black, scale=(0.3, 0.7, 0.7), position=(x, 0.35, z))
tail = [Entity(parent=car, model="cube", scale=(0.5, 0.25, 0.1), position=(x, 0.8, -2.15)) for x in (-0.7, 0.7)]
head = [Entity(parent=car, model="cube", scale=(0.5, 0.25, 0.1), position=(x, 0.8, 2.15)) for x in (-0.7, 0.7)]

obstacle = Entity(model="cube", color=color.orange, scale=(2, 1.6, 1), y=0.8)

# ---- กล้อง: orbit รอบรถ (theta 0 = หลังรถ, 180 = หน้ารถมองกลับมา) ----
# AUTO     : D/N/P มองจากหลังรถ, R สลับไปมองจากด้านหน้า (เห็นสิ่งกีดขวางด้านหลัง)
#            และซูมเข้าใกล้ตอน ADAS เบรกในเกียร์ R
# CHASE    : มองจากหลังรถเสมอ
# REAR VIEW: มองจากด้านหน้ากลับมาเสมอ
# TOP      : มองจากด้านบน    กด C เพื่อสลับโหมด
CAM_MODES = ["AUTO", "CHASE", "REAR VIEW", "TOP"]
cam_mode = 0
cam = dict(theta=0.0, radius=14.0, height=5.5, pitch=12.0)   # ค่าที่แสดงอยู่ (ถูก lerp)


def cam_target(mode, gear, adas):
    """คืนค่า (theta, radius, height, pitch) ที่กล้องควรไปอยู่"""
    if mode == "CHASE":
        return 0.0, 14.0, 5.5, 12.0
    if mode == "REAR VIEW":
        return 180.0, 14.0, 5.5, 12.0
    if mode == "TOP":
        return 0.0, 1.0, 32.0, 88.0
    # AUTO
    if gear == 1:                                    # เกียร์ R
        if adas:
            return 180.0, 9.0, 3.8, 10.0             # เบรกอัตโนมัติ: ซูมเข้า
        return 180.0, 14.0, 5.5, 12.0
    return 0.0, 14.0, 5.5, 12.0


def apply_camera(dt, gear, adas):
    tgt = cam_target(CAM_MODES[cam_mode], gear, adas)
    k = min(1.0, dt * 4.0)
    for key, t in zip(("theta", "radius", "height", "pitch"), tgt):
        cam[key] = lerp(cam[key], t, k)
    th = math.radians(cam["theta"])
    camera.position = (-cam["radius"] * math.sin(th), cam["height"], -cam["radius"] * math.cos(th))
    camera.rotation_x = cam["pitch"]
    camera.rotation_y = cam["theta"]


apply_camera(1.0, 0, 0)

hud = Text(text="", position=window.top_left + Vec2(0.02, -0.02), scale=1.1, color=color.black)
warn = Text(text="", origin=(0, 0), position=(0, 0.3), scale=2.5, color=color.red)
BAR_W = 0.5
Entity(parent=camera.ui, model="quad", color=color.black66, origin=(-.5, 0),
       scale=(BAR_W + 0.01, 0.04), position=(-0.85, -0.42))
bar = Entity(parent=camera.ui, model="quad", color=color.lime, origin=(-.5, 0),
             scale=(BAR_W, 0.03), position=(-0.845, -0.42))

view_speed = 0.0
view_dist = 100.0



def send_cmd(ch: bytes):
    """ส่งคำสั่งตัวอักษรเดียวไปที่บอร์ด (หรือจำลองในโหมด demo)"""
    global demo_reset
    if ser is not None and ser.is_open:
        try:
            ser.write(ch)
            with lock:
                state["msg"] = f"sent {ch.decode()}"
        except Exception as e:
            with lock:
                state["msg"] = f"send error {e}"[:40]
    elif ch == b"R":
        demo_reset = True


def input(key):
    if key == "r":                  # กด R ในหน้าต่าง 3D -> รีเซ็ตแบตเป็น 100%
        send_cmd(b"R")
    elif key == "g" and ser is None:   # โหมด demo: สลับ D <-> R เพื่อทดสอบกล้อง
        global demo_gear
        demo_gear = 1 if demo_gear == 3 else 3
    elif key == "c":                # กด C -> สลับโหมดกล้อง
        global cam_mode
        cam_mode = (cam_mode + 1) % len(CAM_MODES)


def update():
    global view_speed, view_dist
    with lock:
        s = dict(state)
    k = min(1, time.dt * 12)               # lerp ให้ภาพลื่นระหว่างเฟรม 100ms
    view_speed = lerp(view_speed, s["speed"], k)
    view_dist = lerp(view_dist, s["dist"], k)

    direction = -1 if s["gear"] == 1 else 1   # R = ถอยหลัง
    move = view_speed * 0.15 * time.dt * direction
    for st in stripes:
        st.z -= move
        if st.z < ROAD_MIN: st.z += ROAD_LEN
        if st.z > ROAD_MIN + ROAD_LEN: st.z -= ROAD_LEN

    rear = (s["gear"] == 1)                   # R: สิ่งกีดขวางอยู่ด้านหลัง
    gap = 4 + view_dist * 0.35                # dist ต่ำ = ใกล้
    obstacle.z = -gap if rear else gap
    apply_camera(time.dt, s["gear"], s["adas"])
    obstacle.color = color.red if view_dist < SAFE_DIST else color.orange

    braking = s["brake"] or s["adas"] or s["crit"]
    for t in tail:
        t.color = color.red if braking else color.hex('#5a0000')
    for h in head:
        h.color = color.yellow if s["engine"] else color.hex('#464628')

    frac = max(0, min(1, s["batt"] / 1000))
    bar.scale_x = BAR_W * frac
    bar.color = color.red if s["crit"] else (color.yellow if s["low"] else color.lime)

    link = "CONNECTED" if (s["link"] and time.time() - s["last"] < 1) else "NO SIGNAL"
    hud.text = (f"LINK: {link}\n"
                f"PORT: {s['msg'][:28]}\n"
                f"RX: {s['rx']}\n"
                f"ENGINE: {'ON' if s['engine'] else 'OFF'}   GEAR: {GEARS[s['gear'] & 3]}\n"
                f"SPEED: {s['speed']} km/h\n"
                f"DIST: {s['dist']}\n"
                f"BATT: {s['batt'] / 10:.1f}%\n"
                f"[R] reset battery\n"
                f"[C] camera: {CAM_MODES[cam_mode]}")
    warn.text = (("ADAS BRAKING (REVERSE)" if s["gear"] == 1 else "ADAS BRAKING") if s["adas"] else
                 "BATTERY CRITICAL" if s["crit"] else "")


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", default="COM5")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--demo", action="store_true")
    ap.add_argument("--raw", action="store_true", help="print every received line")
    a = ap.parse_args()
    RAW = a.raw
    target = demo_thread if a.demo else (lambda: serial_thread(a.port, a.baud))
    threading.Thread(target=target, daemon=True).start()
    app.run()
