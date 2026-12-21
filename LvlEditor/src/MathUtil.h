// MathUtil.h - small vector / matrix helpers. Matrices use the D3D (row-vector) convention:
// p' = p * M, translation in the 4th row, memory layout identical to D3DMATRIX.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>

struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3() = default;
    Vec3(float a, float b, float c) : x(a), y(b), z(c) {}
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    float operator[](int i) const { return i == 0 ? x : i == 1 ? y : z; }
    float& operator[](int i) { return i == 0 ? x : i == 1 ? y : z; }
};
inline float Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 Cross(const Vec3& a, const Vec3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float Length(const Vec3& a) { return std::sqrt(Dot(a, a)); }
inline Vec3 Normalize(const Vec3& a) { float l = Length(a); return l > 1e-12f ? a * (1.f / l) : Vec3(0, 1, 0); }
inline Vec3 Min(const Vec3& a, const Vec3& b) { return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)}; }
inline Vec3 Max(const Vec3& a, const Vec3& b) { return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)}; }

struct Quat {
    float x = 0, y = 0, z = 0, w = 1;
};

struct Mat4 {
    float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

    static Mat4 Identity() { return Mat4(); }
    // From a munged XFRM: 3 rotation rows + translation (row-vector convention).
    static Mat4 FromXfrm(const float x[12]) {
        Mat4 r;
        for (int row = 0; row < 4; ++row) {
            for (int c = 0; c < 3; ++c) r.m[row * 4 + c] = x[row * 3 + c];
            r.m[row * 4 + 3] = row == 3 ? 1.f : 0.f;
        }
        return r;
    }
    static Mat4 Translation(const Vec3& t) { Mat4 r; r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z; return r; }
    static Mat4 Scale(const Vec3& s) { Mat4 r; r.m[0] = s.x; r.m[5] = s.y; r.m[10] = s.z; return r; }
    static Mat4 FromQuat(const Quat& q, const Vec3& t) {
        Mat4 r;
        float x = q.x, y = q.y, z = q.z, w = q.w;
        r.m[0] = 1 - 2 * (y * y + z * z); r.m[1] = 2 * (x * y + z * w);     r.m[2] = 2 * (x * z - y * w);
        r.m[4] = 2 * (x * y - z * w);     r.m[5] = 1 - 2 * (x * x + z * z); r.m[6] = 2 * (y * z + x * w);
        r.m[8] = 2 * (x * z + y * w);     r.m[9] = 2 * (y * z - x * w);     r.m[10] = 1 - 2 * (x * x + y * y);
        r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z;
        return r;
    }
    // Left-handed look-at / perspective (D3DXMatrixLookAtLH / PerspectiveFovLH).
    static Mat4 LookAt(const Vec3& eye, const Vec3& fwd, const Vec3& upHint) {
        Vec3 z = Normalize(fwd), x = Normalize(Cross(upHint, z)), y = Cross(z, x);
        Mat4 r;
        r.m[0] = x.x; r.m[1] = y.x; r.m[2] = z.x; r.m[3] = 0;
        r.m[4] = x.y; r.m[5] = y.y; r.m[6] = z.y; r.m[7] = 0;
        r.m[8] = x.z; r.m[9] = y.z; r.m[10] = z.z; r.m[11] = 0;
        r.m[12] = -Dot(x, eye); r.m[13] = -Dot(y, eye); r.m[14] = -Dot(z, eye); r.m[15] = 1;
        return r;
    }
    // Right-handed versions (D3DXMatrixLookAtRH / PerspectiveFovRH). SWBF world data is
    // right-handed (checked against the in-game minimaps), so the editor camera uses these.
    static Mat4 LookAtRH(const Vec3& eye, const Vec3& fwd, const Vec3& upHint) {
        Vec3 z = -Normalize(fwd), x = Normalize(Cross(upHint, z)), y = Cross(z, x);
        Mat4 r;
        r.m[0] = x.x; r.m[1] = y.x; r.m[2] = z.x; r.m[3] = 0;
        r.m[4] = x.y; r.m[5] = y.y; r.m[6] = z.y; r.m[7] = 0;
        r.m[8] = x.z; r.m[9] = y.z; r.m[10] = z.z; r.m[11] = 0;
        r.m[12] = -Dot(x, eye); r.m[13] = -Dot(y, eye); r.m[14] = -Dot(z, eye); r.m[15] = 1;
        return r;
    }
    static Mat4 PerspectiveRH(float fovY, float aspect, float zn, float zf) {
        Mat4 r;
        float ys = 1.f / std::tan(fovY * 0.5f), xs = ys / aspect;
        std::memset(r.m, 0, sizeof r.m);
        r.m[0] = xs; r.m[5] = ys; r.m[10] = zf / (zn - zf); r.m[11] = -1; r.m[14] = zn * zf / (zn - zf);
        return r;
    }
    static Mat4 Perspective(float fovY, float aspect, float zn, float zf) {
        Mat4 r;
        float ys = 1.f / std::tan(fovY * 0.5f), xs = ys / aspect;
        std::memset(r.m, 0, sizeof r.m);
        r.m[0] = xs; r.m[5] = ys; r.m[10] = zf / (zf - zn); r.m[11] = 1; r.m[14] = -zn * zf / (zf - zn);
        return r;
    }

    Mat4 operator*(const Mat4& b) const {   // apply this, then b
        Mat4 r;
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j) {
                float s = 0;
                for (int k = 0; k < 4; ++k) s += m[i * 4 + k] * b.m[k * 4 + j];
                r.m[i * 4 + j] = s;
            }
        return r;
    }
    Vec3 Point(const Vec3& p) const {
        return {p.x * m[0] + p.y * m[4] + p.z * m[8] + m[12], p.x * m[1] + p.y * m[5] + p.z * m[9] + m[13],
                p.x * m[2] + p.y * m[6] + p.z * m[10] + m[14]};
    }
    Vec3 Dir(const Vec3& p) const {
        return {p.x * m[0] + p.y * m[4] + p.z * m[8], p.x * m[1] + p.y * m[5] + p.z * m[9], p.x * m[2] + p.y * m[6] + p.z * m[10]};
    }
    Vec3 Row(int r) const { return {m[r * 4], m[r * 4 + 1], m[r * 4 + 2]}; }
    Vec3 TranslationPart() const { return Row(3); }
    // Inverse of a rigid (rotation + translation, possibly scaled) transform via general 4x4 inverse.
    Mat4 Inverse() const {
        const float* a = m;
        float inv[16];
        inv[0] = a[5] * a[10] * a[15] - a[5] * a[11] * a[14] - a[9] * a[6] * a[15] + a[9] * a[7] * a[14] + a[13] * a[6] * a[11] - a[13] * a[7] * a[10];
        inv[4] = -a[4] * a[10] * a[15] + a[4] * a[11] * a[14] + a[8] * a[6] * a[15] - a[8] * a[7] * a[14] - a[12] * a[6] * a[11] + a[12] * a[7] * a[10];
        inv[8] = a[4] * a[9] * a[15] - a[4] * a[11] * a[13] - a[8] * a[5] * a[15] + a[8] * a[7] * a[13] + a[12] * a[5] * a[11] - a[12] * a[7] * a[9];
        inv[12] = -a[4] * a[9] * a[14] + a[4] * a[10] * a[13] + a[8] * a[5] * a[14] - a[8] * a[6] * a[13] - a[12] * a[5] * a[10] + a[12] * a[6] * a[9];
        inv[1] = -a[1] * a[10] * a[15] + a[1] * a[11] * a[14] + a[9] * a[2] * a[15] - a[9] * a[3] * a[14] - a[13] * a[2] * a[11] + a[13] * a[3] * a[10];
        inv[5] = a[0] * a[10] * a[15] - a[0] * a[11] * a[14] - a[8] * a[2] * a[15] + a[8] * a[3] * a[14] + a[12] * a[2] * a[11] - a[12] * a[3] * a[10];
        inv[9] = -a[0] * a[9] * a[15] + a[0] * a[11] * a[13] + a[8] * a[1] * a[15] - a[8] * a[3] * a[13] - a[12] * a[1] * a[11] + a[12] * a[3] * a[9];
        inv[13] = a[0] * a[9] * a[14] - a[0] * a[10] * a[13] - a[8] * a[1] * a[14] + a[8] * a[2] * a[13] + a[12] * a[1] * a[10] - a[12] * a[2] * a[9];
        inv[2] = a[1] * a[6] * a[15] - a[1] * a[7] * a[14] - a[5] * a[2] * a[15] + a[5] * a[3] * a[14] + a[13] * a[2] * a[7] - a[13] * a[3] * a[6];
        inv[6] = -a[0] * a[6] * a[15] + a[0] * a[7] * a[14] + a[4] * a[2] * a[15] - a[4] * a[3] * a[14] - a[12] * a[2] * a[7] + a[12] * a[3] * a[6];
        inv[10] = a[0] * a[5] * a[15] - a[0] * a[7] * a[13] - a[4] * a[1] * a[15] + a[4] * a[3] * a[13] + a[12] * a[1] * a[7] - a[12] * a[3] * a[5];
        inv[14] = -a[0] * a[5] * a[14] + a[0] * a[6] * a[13] + a[4] * a[1] * a[14] - a[4] * a[2] * a[13] - a[12] * a[1] * a[6] + a[12] * a[2] * a[5];
        inv[3] = -a[1] * a[6] * a[11] + a[1] * a[7] * a[10] + a[5] * a[2] * a[11] - a[5] * a[3] * a[10] - a[9] * a[2] * a[7] + a[9] * a[3] * a[6];
        inv[7] = a[0] * a[6] * a[11] - a[0] * a[7] * a[10] - a[4] * a[2] * a[11] + a[4] * a[3] * a[10] + a[8] * a[2] * a[7] - a[8] * a[3] * a[6];
        inv[11] = -a[0] * a[5] * a[11] + a[0] * a[7] * a[9] + a[4] * a[1] * a[11] - a[4] * a[3] * a[9] - a[8] * a[1] * a[7] + a[8] * a[3] * a[5];
        inv[15] = a[0] * a[5] * a[10] - a[0] * a[6] * a[9] - a[4] * a[1] * a[10] + a[4] * a[2] * a[9] + a[8] * a[1] * a[6] - a[8] * a[2] * a[5];
        float det = a[0] * inv[0] + a[1] * inv[4] + a[2] * inv[8] + a[3] * inv[12];
        Mat4 r;
        if (std::fabs(det) < 1e-20f) return r;
        det = 1.f / det;
        for (int i = 0; i < 16; ++i) r.m[i] = inv[i] * det;
        return r;
    }
};

// Ray / box test in the box's own space. Returns the distance along the ray or -1.
inline float RayBox(const Vec3& o, const Vec3& d, const Vec3& mn, const Vec3& mx) {
    float t0 = -1e30f, t1 = 1e30f;
    for (int i = 0; i < 3; ++i) {
        if (std::fabs(d[i]) < 1e-9f) {
            if (o[i] < mn[i] || o[i] > mx[i]) return -1;
            continue;
        }
        float a = (mn[i] - o[i]) / d[i], b = (mx[i] - o[i]) / d[i];
        if (a > b) std::swap(a, b);
        t0 = std::max(t0, a);
        t1 = std::min(t1, b);
        if (t0 > t1) return -1;
    }
    if (t1 < 0) return -1;
    return t0 >= 0 ? t0 : 0.f;
}
