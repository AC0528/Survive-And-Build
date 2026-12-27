#include<graphics.h>
#include<psapi.h>
#include<bits/stdc++.h>
#include<windows.h>
#include<gl\GL.h>
#pragma comment(lib, "opengl32.lib")
using namespace std;
#define stdX 900
#define stdY 900
#define lazy 3//lazy越大，画质越粗糙，程序越稳定；lazy越小，画质越精细，程序越不稳定
#define screenZ 400//screenZ越大，视野越狭窄，反之越宽阔
#define L 20//光照强度，L越大，光越强，阴影越明显；L越小，光越弱，阴影越不明显
#define maxcubecnt 100001
#define nearZ 1//AI，只有摄像机离立方体至少有nearZ的距离时，才会渲染
#define left_mouse WM_LBUTTONDOWN
#define right_mouse WM_RBUTTONDOWN
#define mouse_wheel WM_MOUSEWHEEL
//图片总数
#define picturecnt 15
//关于图片编号的宏（有一部分存在blocks_picture_id中）
#define pictureid_mouse 0//鼠标图片编号
#define pictureid_item_air 1//空气物品图片编号
#define pictureid_item_dirt 2//泥土方块物品图片编号
#define pictureid_item_stone 3//石头方块物品图片编号
//泥土方块占用4个编号位置
#define pictureid_item_wood 8//木头物品图片编号
//木头方块占用3个编号位置
#define pictureid_item_leaf_block 12//树叶方块物品图片编号
//石头方块占用1个编号位置
//树叶方块占用1个编号位置
//3D沙盒游戏
//From所属结构宏
#define from_cnt 2//所属结构数
#define FROM_nothing 0//不属于任何结构
#define FROM_tree 1//属于树结构
//血条厚度
#define HP_B 20
//血条同比长度
#define HP_A 20
//有多少个区域块
#define chunkX 5
#define chunkY 25
#define chunkZ 25
//每个区域块大小
#define worldX 10
#define worldY 10
#define worldZ 10
//方块大小
#define blocksize 100
//方块高亮强度
#define lightblock_num 70
//最远交互距离
#define mostfar 5
//基础功能
#define thingcnt 5//物品数量
#define playertall 2//玩家身高
//物品id
#define air 0//空气
#define dirt 1//泥土
#define stone 2//石头
#define wood 3//木头
#define leaf_block 4//树叶方块
//由3d引擎-V2.0改编
struct XYZ {
	double x, y, z;
	bool operator==(const XYZ &a)const {
		return (x == a.x&&y == a.y&&z == a.z);
	}
};
//AI，天空的图片和纹理
IMAGE sky_picture;
GLuint sky_texture;

int format;
HDC hdc;
IMAGE UI(stdX, stdY);//让easyX和openGL和睦相处
GLuint UItexture;
int xuanran_far = 1;//渲染距离，以区域块为单位
short gamemode = 0;//游戏模式：0建造模式，1生存模式，2透视模式
bool inf_block = 0;//无限方块
bool fast_destroy = 0;//快速破坏方块
int HP = 20;//血量
int blocks_picture_id[thingcnt][6];//存储每个方块的六个面的图片id，在prepare函数中初始化
int screen[stdY][stdX];
XYZ player_pianyi = {};//轻微偏移
double speed = 20;//速度

struct XY {
	int x, y;
	void swapxy() {
		swap(x, y);
	}
};
struct dXY {
	double x, y;
};
struct cube_c {
	XYZ location = { 0,0,0 };
	array<bool, 6>face = { 0 };//渲染哪些面（前、后、上、下、左、右）
	int color = LIGHTGRAY;
	int a = 0, b = 0, h = 0;
	array<int, 6>picture_id = { -1,-1,-1,-1,-1,-1 };
	int shendu = L;
};

struct item_C {
	int pictureid = 0;//贴图id
	int id = -1;//物品id
	vector<int>status_int;//状态栏int
	vector<item_C>status_item;//状态栏item
	int item_a, item_b;//物品在背包中占得大小
};
item_C bag[10][7];
bool bag_hasitem[10][7];
item_C hand[5][5];
bool hand_hasitem[5][5];
IMAGE pictures[picturecnt];//图片
GLuint textures[picturecnt];//给openGL用的纹理
XYZ playerchunk = { chunkX / 2,chunkY / 2,chunkZ / 2 };
XYZ playerlocation = { 5,worldY / 2,worldZ / 2 };
array<bool, 6>lightway_ = { 0,0,1,0,0,0 };//场景光从哪里照，0:最后面往前，1:最前面往后 ，2:从上往下，3:从下往上，4:从左往右，5:从右往左
XY mid = { stdX / 2 + 1,stdY / 2 + 1 };
XYZ camera = { 0,0,0 };
cube_c cubes[maxcubecnt];
int cubecolor = LIGHTGRAY;
int cubecnt = 0;
int cube_a = 100, cube_b = 100, cube_h = 100;

bool keydown(char key) {//AI
	return (GetAsyncKeyState(key) & 0x8000);
}
//AI生成开始：高速多边形填充（直接写EasyX绘图缓冲，避免逐像素GDI调用；纯新增，不改动任何原有代码）
//接口与行为对齐EasyX fillpolygon：顶点数组+顶点数；不传color时使用当前画刷颜色。
void fillRectGPU(POINT* p, int n, COLORREF color = -2) {
	if (n < 3) return;
	if (color == (COLORREF)-2) color = getfillcolor();
	//BeginBatchDraw后，GetImageBuffer拿到的是批量缓冲，写入后由FlushBatchDraw统一上屏
	DWORD* buf = GetImageBuffer(NULL);
	if (!buf) { fillpolygon(p, n); return; }//拿不到缓冲时退回EasyX原实现
	//颜色转为缓冲格式0x00RRGGBB
	DWORD c = ((DWORD)GetRValue(color) << 16) | ((DWORD)GetGValue(color) << 8) | (DWORD)GetBValue(color);
	//包围盒
	int minY = p[0].y, maxY = p[0].y;
	for (int i = 1; i < n; i++) {
		if (p[i].y < minY) minY = p[i].y;
		if (p[i].y > maxY) maxY = p[i].y;
	}
	if (minY < 0) minY = 0;
	if (maxY > stdY - 1) maxY = stdY - 1;
	//扫描线填充（奇偶规则，与GDI一致）
	int xs[64];//单条扫描线与多边形的交点，方块面只有4个顶点，64足够
	for (int y = minY; y <= maxY; y++) {
		int cnt = 0;
		for (int i = 0; i < n; i++) {
			int j = (i + 1) % n;
			int y1 = p[i].y, y2 = p[j].y;
			if (y1 == y2) continue;
			if ((y >= y1 && y < y2) || (y >= y2 && y < y1)) {
				int x = p[i].x + (int)((double)(y - y1) * (p[j].x - p[i].x) / (y2 - y1));
				if (cnt < 64) xs[cnt++] = x;
			}
		}
		for (int a = 0; a < cnt; a++) for (int b = a + 1; b < cnt; b++) if (xs[b] < xs[a]) { int t = xs[a]; xs[a] = xs[b]; xs[b] = t; }
		DWORD* row = buf + (long long)y * stdX;
		for (int a = 0; a + 1 < cnt; a += 2) {
			int x1 = xs[a], x2 = xs[a + 1];
			if (x1 < 0) x1 = 0;
			if (x2 > stdX - 1) x2 = stdX - 1;
			for (int x = x1; x <= x2; x++) row[x] = c;
		}
	}
}
//AI生成结束
int mousedown(int key) {//AI
	if (!MouseHit()) {
		return 0;
	}
	MOUSEMSG msg;
	msg = GetMouseMsg();
	if (msg.uMsg == left_mouse) {
		return msg.mkLButton;
	}
	else if (msg.uMsg == right_mouse) {
		return msg.mkRButton;
	}
	return 0;
}
struct block_C {//方块
	vector<cube_c>block_cubes;
	string name = "nothing";//名字
	int id = 0;//编号
	int V;//电压（为电路准备）
	bool can_block_player = 0;//能否阻挡玩家
	bool display = 0;//是否显示
	bool is_block = 0;//是否是一个方块
	bool can_block_blocks = 0;//能否让其他方块放置
	int destroytime = 0;//破坏时间
	bool candestroy = 0;//能否破坏
	bool canset = 0;//能否放置
	bool full = 1;//是不是完整方块
	item_C item;//物品
	int from;//属于什么结构

	void set(string nm, int idx, int picid, int item_a, int item_b, int Destroytime, bool Candestroy = 1, bool Canset = 1, bool Is_block = 1, bool Can_block_blocks = 1, bool Can_block_player = 1, int Vcc = 0, bool Display = 1, bool Full = 1) {
		name = nm;
		id = idx;
		item.id = idx;
		destroytime = Destroytime;
		candestroy = Candestroy;
		canset = Canset;
		is_block = Is_block;
		can_block_blocks = Can_block_blocks;
		can_block_player = Can_block_player;
		V = Vcc;
		display = Display;
		full = Full;
		item.pictureid = picid;
		item.item_a = item_a;
		item.item_b = item_b;
	}
};
block_C blocks[thingcnt];
pair<item_C, block_C>survive_destroy[2];//生存模式破坏
struct chunk_C {//区块
	block_C blocks[worldX][worldY][worldZ];
	bool draw_ = 0;
};
void leave() {
	//while (ShowCursor(TRUE) < 0);
	ShowCursor(TRUE);
	//	showmouse(1);
	closegraph();
	EndBatchDraw();
	exit(0);
}
chunk_C chunks[chunkX][chunkY][chunkZ];
XY to_XY(dXY a) {
	a.x = round(a.x) + mid.x;
	a.y = round(a.y) + mid.y;
	a.x = stdX - a.x;
	return { long(a.x),long(a.y) };
}
XYZ round_block(XYZ a) {
	a.x = round(a.x / blocksize);
	a.y = round(a.y / blocksize);
	a.z = round(a.z / blocksize);
	a.x *= blocksize;
	a.y *= blocksize;
	a.z *= blocksize;
	return a;
}
XYZ round_XYZ(XYZ a) {
	a.x = round(a.x);
	a.y = round(a.y);
	a.z = round(a.z);
	a.x += 0;
	a.y += 0;
	a.z += 0;
	return a;
}
inline double K(dXY a, dXY b) {
	double k = (a.y - b.y) / (a.x - b.x);
	return k;
}
inline dXY lerp(dXY a, dXY b, double t)//AI
{
	return {
		a.x + (b.x - a.x) * t,
		a.y + (b.y - a.y) * t
	};
}
DWORD get_pic(int id, int x, int y)//AI
{
	IMAGE* img = &pictures[id];

	int w = img->getwidth();
	int h = img->getheight();

	if (x < 0 || x >= w || y < 0 || y >= h)
		return -1;

	DWORD* p = GetImageBuffer(img);

	DWORD color = p[y * w + x];

	// AARRGGBB
	BYTE a = (color >> 24) & 0xFF;
	BYTE r = (color >> 16) & 0xFF;
	BYTE g = (color >> 8) & 0xFF;
	BYTE b = color & 0xFF;

	if (a == 0)
		return -1;

	return RGB(r, g, b);
}
double xuanzhuanx = 0, xuanzhuany = 0;
void draw_texture(XY a, XY b, XY c, XY d,int shendu, int picture_id = -1) {//AI，openGL
	a.swapxy();
	b.swapxy();
	c.swapxy();
	d.swapxy();

	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, textures[picture_id]);

	//glColor3ub(255+shendu, 255+shendu, 255+shendu);
	glColor3ub(180-shendu, 180-shendu, 180-shendu);

	glBegin(GL_QUADS);

	glTexCoord2f(0, 0); glVertex2d(a.x, a.y);
	glTexCoord2f(1, 0); glVertex2d(b.x, b.y);
	glTexCoord2f(1, 1); glVertex2d(c.x, c.y);
	glTexCoord2f(0, 1); glVertex2d(d.x, d.y);

	glEnd();

	glDisable(GL_TEXTURE_2D);
}
inline void draw_poly4(
	dXY a, dXY b, dXY c, dXY d,
	int picture_id = -1,
	int shendu = 0
)
{//AI
	// 不贴图，暂时用cpu高速画图（此处有问题，但是暂时不用管）
	if (picture_id < 0)
	{
		POINT p[4] = {
			{to_XY(a).y, to_XY(a).x},
			{to_XY(b).y, to_XY(b).x},
			{to_XY(c).y, to_XY(c).x},
			{to_XY(d).y, to_XY(d).x}
		};

		fillRectGPU(p, 4);
		return;
	}
	//贴图，使用openGL
	draw_texture(to_XY(a), to_XY(b), to_XY(c), to_XY(d),shendu,picture_id);
}
inline array<int, 6> get_array_6(int x[6]) {
	return { x[0],x[1],x[2],x[3],x[4],x[5] };
}

inline dXY get_point(XYZ a, double xuanzhuanx = 0, double xuanzhuany = 0) {
	double X, Y, Z;
	dXY x1, y1, z1, z2;
	Z = a.z;
	//提前处理y,z，得出旋转后应在的位置
	Y = a.y;
	a.y = Y * cos(xuanzhuany) - Z * sin(xuanzhuany);
	a.z = Y * sin(xuanzhuany) + Z * cos(xuanzhuany);
	//提前处理x,z，得出旋转后应在的位置
	X = a.x;
	Z = a.z;
	a.x = X * cos(xuanzhuanx) - Z * sin(xuanzhuanx);
	a.z = X * sin(xuanzhuanx) + Z * cos(xuanzhuanx);
	//	if(a.z+camera.z>1000){
	//		return {stdX*2,stdY*2};
	//	}
	if (a.z < camera.z - nearZ) {
		return { stdX * 2,stdY * 2 };
	}
	if (abs(a.z - camera.z) < 0.01) {
		return { stdX * 2,stdY * 2 };
	}
	//预处理
	if (a.z < camera.z) {
		return { stdX * 2,stdY * 2 };//画到看不见的位置
	}
	double x, y, z;
	z = camera.z + screenZ;
	//处理x,z，得出新x
	double k = K({ a.z,a.x }, { camera.z,camera.x });
	x = k * z;
	//处理y,z，得出新y
	k = K({ a.z,a.y }, { camera.z,camera.y });
	y = k * z;
	//	cout << "camera: "
	//     << camera.x << " "
	//     << camera.y << " "
	//     << camera.z << endl;
	//
	//	cout << "point: "
	//     << a.x << " "
	//     << a.y << " "
	//     << a.z << endl;
		//返回

	return { x,y };
}
inline void draw_rect(XYZ a, int len, bool fill_ = 1) {
	len /= 2;
	dXY points[4];
	points[0] = get_point({ a.x + len,a.y - len,a.z });
	points[1] = get_point({ a.x + len,a.y + len,a.z });
	points[2] = get_point({ a.x - len,a.y + len,a.z });
	points[3] = get_point({ a.x - len,a.y - len,a.z });
	//	for(int i=0;i<4;i++){
	//		cout<<points[i].x<<' '<<points[i].y<<"\n";
	//	}
	draw_poly4(points[0], points[1], points[2], points[3]);
}
struct faces_C {
	int id;
	double dis = 0;
};
inline bool faces_cmp_dis(faces_C x, faces_C y) {
	return x.dis > y.dis;
}
inline double point_distance(XYZ a, XYZ b)//AI
{
	double x = a.x - b.x;
	double y = a.y - b.y;
	double z = a.z - b.z;

	return x * x + y * y + z * z;
}
inline void draw_cube(XYZ a, int a_, int b_, int h_, int color = LIGHTGRAY, array <bool, 6> lightway = { 0,0,0,0,0,0 }, array<bool, 6> face = { 0,0,0,0,0,0 }, array<int, 6> pictureid = { -1,-1,-1,-1,-1,-1 }, int shendu = L, double xuanzhuanx = 0, double xuanzhuany = 0) {
	a_ /= 2;
	b_ /= 2;
	h_ /= 2;
	const int SHENDU = shendu;
	int R, G, B;
	R = GetRValue(color);
	G = GetGValue(color);
	B = GetBValue(color);
	int r, g, b;
	//获取渲染先后顺序
	faces_C faces[6];
	faces[0] = { 0,abs(point_distance({a.x,a.y,a.z - b_},camera)) };//正面
	faces[1] = { 1,abs(point_distance({a.x,a.y,a.z + b_},camera)) };//后面
	faces[2] = { 2,abs(point_distance({a.x + h_,a.y,a.z},camera)) };//上面
	faces[3] = { 3,abs(point_distance({a.x - h_,a.y,a.z},camera)) };//下面
	faces[4] = { 4,abs(point_distance({a.x,a.y - a_,a.z},camera)) };//左面
	faces[5] = { 5,abs(point_distance({a.x,a.y + a_,a.z},camera)) };//右面
	sort(faces, faces + 6, faces_cmp_dis);
	//获取正面坐标
	dXY points1[4];
	//	cout<<a.z-len<<"\n";
	//	if(a.z-b_<=camera.z){
	//		return ;//什么都不用画
	//	}
	points1[0] = get_point({ a.x + h_,a.y - a_,a.z - b_ }, xuanzhuanx, xuanzhuany);
	points1[1] = get_point({ a.x + h_,a.y + a_,a.z - b_ }, xuanzhuanx, xuanzhuany);
	points1[2] = get_point({ a.x - h_,a.y + a_,a.z - b_ }, xuanzhuanx, xuanzhuany);
	points1[3] = get_point({ a.x - h_,a.y - a_,a.z - b_ }, xuanzhuanx, xuanzhuany);
	for (int i = 0; i < 4; i++) {
		if (points1[i].x == stdX * 2) {
			return;
		}
	}
	//获取后面坐标
	dXY points2[4];
	points2[0] = get_point({ a.x + h_,a.y - a_,a.z + b_ }, xuanzhuanx, xuanzhuany);
	points2[1] = get_point({ a.x + h_,a.y + a_,a.z + b_ }, xuanzhuanx, xuanzhuany);
	points2[2] = get_point({ a.x - h_,a.y + a_,a.z + b_ }, xuanzhuanx, xuanzhuany);
	points2[3] = get_point({ a.x - h_,a.y - a_,a.z + b_ }, xuanzhuanx, xuanzhuany);
	for (int i = 0; i < 4; i++) {
		if (points2[i].x == stdX * 2) {
			return;
		}
	}
	shendu = SHENDU;
	for (int i = 3; i < 6; i++) {
		if (faces[i].id == 0 && face[0] == 1) {
			//画前面
			shendu = SHENDU;
			if (lightway[0]) r = R + L, g = G + L, b = B + L, shendu -= L;
			else if (lightway[1]) r = R - L * 2, g = G - L * 2, b = B - L * 2, shendu += L * 2;
			else r = R - L, g = G - L, b = B - L, shendu += L;
			r = min(r, 255);
			r = max(r, 0);
			g = min(g, 255);
			g = max(g, 0);
			b = min(b, 255);
			b = max(b, 0);
			setcolor(RGB(r, g, b));
			setfillcolor(RGB(r, g, b));
			draw_poly4(points1[0], points1[1], points1[2], points1[3], pictureid[0], shendu);
		}
		else if (faces[i].id == 1 && face[1] == 1) {
			//画后面
			shendu = SHENDU;
			if (lightway[1]) r = R + L, g = G + L, b = B + L, shendu -= L;
			else if (lightway[0]) r = R - L * 2, g = G - L * 2, b = B - L * 2, shendu += L * 2;
			else r = R - L, g = G - L, b = B - L, shendu += L;
			r = min(r, 255);
			r = max(r, 0);
			g = min(g, 255);
			g = max(g, 0);
			b = min(b, 255);
			b = max(b, 0);
			setcolor(RGB(r, g, b));
			setfillcolor(RGB(r, g, b));
			draw_poly4(points2[0], points2[1], points2[2], points2[3], pictureid[1], shendu);
		}
		else if (faces[i].id == 2 && face[2] == 1) {
			//画上面
			shendu = SHENDU;
			if (lightway[2]) r = R + L, g = G + L, b = B + L, shendu -= L;
			else if (lightway[3]) r = R - L * 2, g = G - L * 2, b = B - L * 2, shendu += L * 2;
			else r = R - L, g = G - L, b = B - L, shendu += L;
			r = min(r, 255);
			r = max(r, 0);
			g = min(g, 255);
			g = max(g, 0);
			b = min(b, 255);
			b = max(b, 0);
			setcolor(RGB(r, g, b));
			setfillcolor(RGB(r, g, b));
			draw_poly4(points1[0], points1[1], points2[1], points2[0], pictureid[2], shendu);
		}
		else if (faces[i].id == 3 && face[3] == 1) {
			//画下面
			shendu = SHENDU;
			if (lightway[3]) r = R + L, g = G + L, b = B + L, shendu -= L;
			else if (lightway[2]) r = R - L * 2, g = G - L * 2, b = B - L * 2, shendu += L * 2;
			else r = R - L, g = G - L, b = B - L, shendu += L;
			r = min(r, 255);
			r = max(r, 0);
			g = min(g, 255);
			g = max(g, 0);
			b = min(b, 255);
			b = max(b, 0);
			setcolor(RGB(r, g, b));
			setfillcolor(RGB(r, g, b));
			draw_poly4(points1[2], points1[3], points2[3], points2[2], pictureid[3], shendu);
		}
		else if (faces[i].id == 4 && face[4] == 1) {
			//画左边
			shendu = SHENDU;
			if (lightway[4]) r = R + L, g = G + L, b = B + L, shendu -= L;
			else if (lightway[5]) r = R - L * 2, g = G - L * 2, b = B - L * 2, shendu += L * 2;
			else r = R - L, g = G - L, b = B - L, shendu += L;
			r = min(r, 255);
			r = max(r, 0);
			g = min(g, 255);
			g = max(g, 0);
			b = min(b, 255);
			b = max(b, 0);
			setcolor(RGB(r, g, b));
			setfillcolor(RGB(r, g, b));
			draw_poly4(points1[0], points1[3], points2[3], points2[0], pictureid[4], shendu);
		}
		else if (faces[i].id == 5 && face[5] == 1) {
			//画右边
			shendu = SHENDU;
			if (lightway[5]) r = R + L, g = G + L, b = B + L, shendu -= L;
			else if (lightway[4]) r = R - L * 2, g = G - L * 2, b = B - L * 2, shendu += L * 2;
			else r = R - L, g = G - L, b = B - L, shendu += L;
			r = min(r, 255);
			r = max(r, 0);
			g = min(g, 255);
			g = max(g, 0);
			b = min(b, 255);
			b = max(b, 0);
			setcolor(RGB(r, g, b));
			setfillcolor(RGB(r, g, b));
			draw_poly4(points1[1], points1[2], points2[2], points2[1], pictureid[5], shendu);
		}
	}
}
void push_shift() {
	//AI，按下shift
	INPUT input = {};
	input.type = INPUT_KEYBOARD;
	input.ki.wVk = VK_SHIFT;

	SendInput(1, &input, sizeof(INPUT));
	//AI，松开shift
	input = {};
	input.type = INPUT_KEYBOARD;
	input.ki.wVk = VK_SHIFT;
	input.ki.dwFlags = KEYEVENTF_KEYUP;

	SendInput(1, &input, sizeof(INPUT));
}
inline double cube_max_distance(cube_c c)//AI
{
	double a = c.a / 2.0;
	double b = c.b / 2.0;
	double h = c.h / 2.0;

	double maxdis = 0;

	for (int x : {-1, 1})
	{
		for (int y : {-1, 1})
		{
			for (int z : {-1, 1})
			{
				XYZ p = {
					c.location.x + x * h,
					c.location.y + y * a,
					c.location.z + z * b
				};

				maxdis = max(maxdis, point_distance(p, camera));
			}
		}
	}

	return maxdis;
}
inline bool in_fanwei(XY x, XY fanwei1, XY fanwei2) {
	return (x.x > fanwei1.x&&x.x<fanwei2.x&&x.y>fanwei1.y&&x.y < fanwei2.y);
}
inline void check_leave() {
	if (keydown('M')) {
		leave();
	}
}
HWND hwnd;
void check_foreground_window() {
	//AI，让窗口始终在最前方
	if (GetForegroundWindow() != hwnd) {
		SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
	}
}
void setting() {
	SetWorkingImage(nullptr);
	FlushBatchDraw();
	cleardevice();
	setcolor(RGB(255, 255, 255));
	XY mouseXY = { 0,0 };
	FlushMouseMsgBuffer();
	const int MENU_MAIN = 0;//开始菜单
	const int MENU_CHEAT = 1;//作弊菜单
	int menu = MENU_MAIN;
	bool pressleft = 0;
	bool pressright = 0;
	int wheel = 0;
	while (1) {
		check_leave();
		if (keydown('F')) {
			check_foreground_window();
		}
		//模拟鼠标系统
		pressleft = mousedown(left_mouse);
		pressright = mousedown(right_mouse);
		wheel = mousedown(mouse_wheel);
		POINT p;
		GetCursorPos(&p);
		if (mouseXY.x - (mid.x - p.x) >= 0 && mouseXY.x - (mid.x - p.x) <= stdX && mouseXY.y - (mid.y - p.y) >= 0 && mouseXY.y - (mid.y - p.y) <= stdY) {
			mouseXY.x -= mid.x - p.x;
			mouseXY.y -= mid.y - p.y;
		}
		SetCursorPos(mid.y, mid.x);
		//画UI
			//无论在那个菜单都会显示的UI
		outtextxy(400, 100, "设置");
		outtextxy(800, 100, "X");
		if (gamemode == 1) {//作弊模式菜单切换UI（生存模式变暗，暗示不可用）
			setcolor(RGB(20, 20, 20));
			outtextxy(5, 100, "作弊菜单");
		}
		else {
			setcolor(WHITE);
			outtextxy(5, 100, "作弊菜单");
		}
		outtextxy(5, 70, "开始菜单");//开始菜单切换UI
			//作弊菜单UI
		if (menu == MENU_CHEAT) {//无限方块
			outtextxy(300, 300, "无限方块：");
			if (inf_block) {
				outtextxy(300, 320, "开");
			}
			else {
				outtextxy(300, 320, "关");
			}
		}
		if (menu == MENU_CHEAT) {//快速破坏方块UI
			outtextxy(400, 300, "快速破坏方块：");
			if (fast_destroy) {
				outtextxy(400, 320, "开");
			}
			else {
				outtextxy(400, 320, "关");
			}
		}
		//绘制模拟鼠标
		putimage(mouseXY.x, mouseXY.y, &pictures[pictureid_mouse], SRCPAINT);
		//处理按钮
			//所有菜单都有的按钮
		if (in_fanwei(mouseXY, { 775,75 }, { 825,125 }) && pressleft) {//退出按钮
			//push_shift();
			break;
		}
		if (in_fanwei(mouseXY, { 0,90 }, { 80,110 }) && pressleft) {//作弊菜单按钮
			menu = MENU_CHEAT;
		}
		if (in_fanwei(mouseXY, { 0,50 }, { 80,90 }) && pressleft) {//开始菜单按钮
			menu = MENU_MAIN;
		}
		//作弊菜单有的按钮
		if (in_fanwei(mouseXY, { 290,310 }, { 310,330 }) && pressleft) {//无限方块按钮
			inf_block = !inf_block;
		}
		if (in_fanwei(mouseXY, { 390,310 }, { 410,330 }) && pressleft) {//快速破坏方块按钮
			fast_destroy = !fast_destroy;
		}
		FlushBatchDraw();
		Sleep(10);
		cleardevice();
	}
	FlushBatchDraw();
	cleardevice();
	SetWorkingImage(&UI);
}
XYZ get_truelocation(XYZ location, XYZ chunk) {//AI
	while (location.x < 0) {
		if (chunk.x > 0) {
			location.x += worldX;
		}
		else {
			location.x = 0;
			break;
		}
	}

	while (location.x >= worldX) {
		if (chunk.x < chunkX - 1) {
			location.x -= worldX;
		}
		else {
			location.x = worldX - 1;
			break;
		}
	}

	while (location.y < 0) {
		if (chunk.y > 0) {
			location.y += worldY;
		}
		else {
			location.y = 0;
			break;
		}
	}

	while (location.y >= worldY) {
		if (chunk.y < chunkY - 1) {
			location.y -= worldY;
		}
		else {
			location.y = worldY - 1;
			break;
		}
	}

	while (location.z < 0) {
		if (chunk.z > 0) {
			location.z += worldZ;
		}
		else {
			location.z = 0;
			break;
		}
	}

	while (location.z >= worldZ) {
		if (chunk.z < chunkZ - 1) {
			location.z -= worldZ;
		}
		else {
			location.z = worldZ - 1;
			break;
		}
	}

	return location;
}
XYZ get_truechunk(XYZ location, XYZ chunk) {//AI
	while (location.x < 0) {
		if (chunk.x > 0) {
			location.x += worldX;
			chunk.x--;
		}
		else {
			break;
		}
	}

	while (location.x >= worldX) {
		if (chunk.x < chunkX - 1) {
			location.x -= worldX;
			chunk.x++;
		}
		else {
			break;
		}
	}

	while (location.y < 0) {
		if (chunk.y > 0) {
			location.y += worldY;
			chunk.y--;
		}
		else {
			break;
		}
	}

	while (location.y >= worldY) {
		if (chunk.y < chunkY - 1) {
			location.y -= worldY;
			chunk.y++;
		}
		else {
			break;
		}
	}

	while (location.z < 0) {
		if (chunk.z > 0) {
			location.z += worldZ;
			chunk.z--;
		}
		else {
			break;
		}
	}

	while (location.z >= worldZ) {
		if (chunk.z < chunkZ - 1) {
			location.z -= worldZ;
			chunk.z++;
		}
		else {
			break;
		}
	}

	return chunk;
}
pair<bool, pair<XYZ, XYZ>> getblock_straight(XYZ location, XYZ chunk, bool get_this = 1, double xuanzhuanx = 0, double xuanzhuany = 0) {//获取以locaton,chunk为基准点，旋转xuanzhuanx,xuanzhuany后，get_this为1时获取直线往前的第一个方块坐标（要求：直线往前的第一个方块不是air），否则获取直线往前的第一个方块的前一个方块的坐标（要求：直线往前的第一个方块can_block_blocks==1&&is_block==1，前一个方块is_block==0） 
	XYZ temp = location;
	location = get_truelocation(location, chunk);
	chunk = get_truechunk(temp, chunk);
	XYZ move_;
	//	move_.x = sin(xuanzhuanx) * cos(xuanzhuany);
	//	move_.y = sin(xuanzhuany);
	//	move_.z = cos(xuanzhuanx) * cos(xuanzhuany);
		//AI
	move_.x = sin(xuanzhuanx);
	move_.y = cos(xuanzhuanx) * sin(xuanzhuany);
	move_.z = cos(xuanzhuanx) * cos(xuanzhuany);
	//	XYZ test = {
	//	    playerlocation.x + move_.x * 5,
	//	    playerlocation.y + move_.y * 5,
	//	    playerlocation.z + move_.z * 5
	//	};
	//	
	//	XY p = to_XY(get_point(test, xuanzhuanx, xuanzhuany));
	//	
	//	cout << "screen = "
	//	     << p.x << ' ' << p.y
	//	     << "  center = "
	//	     << mid.x << ' ' << mid.y
	//	     << endl;
	//	move_=round_XYZ(move_);
	//cout<<move_.x<<' '<<move_.y<<' '<<move_.z<<"\n";
	for (double i = 0.5; i <= mostfar; i += 0.1) {
		XYZ now = location;
		XYZ now_front = location;
		now.x += move_.x*i;
		now.y += move_.y*i;
		now.z += move_.z*i;
		now_front.x += move_.x*(i - 1);
		now_front.y += move_.y*(i - 1);
		now_front.z += move_.z*(i - 1);
		now = round_XYZ(now);
		//		cout<<now.x<<' '<<now.y<<' '<<now.z<<'\n';
		now_front = round_XYZ(now_front);
		XYZ truechunk, truelocation;
		XYZ truechunk_front, truelocation_front;
		truechunk = get_truechunk(now, chunk);
		truelocation = get_truelocation(now, chunk);
		truechunk_front = get_truechunk(now_front, chunk);
		truelocation_front = get_truelocation(now_front, chunk);
		if (get_this == 0 && chunks[long(truechunk.x)][long(truechunk.y)][long(truechunk.z)].blocks[long(truelocation.x)][long(truelocation.y)][long(truelocation.z)].can_block_blocks == 1 && chunks[long(truechunk.x)][long(truechunk.y)][long(truechunk.z)].blocks[long(truelocation.x)][long(truelocation.y)][long(truelocation.z)].is_block == 1 && chunks[long(truechunk_front.x)][long(truechunk_front.y)][long(truechunk_front.z)].blocks[long(truelocation_front.x)][long(truelocation_front.y)][long(truelocation_front.z)].is_block == 0) {
			if (i > 1) {
				//找到了
				return { 1,{truelocation_front,truechunk_front} };
			}
		}
		if (get_this == 1 && chunks[long(truechunk.x)][long(truechunk.y)][long(truechunk.z)].blocks[long(truelocation.x)][long(truelocation.y)][long(truelocation.z)].id != air) {
			if (1 || truelocation.x != location.x || truelocation.y != location.y || truelocation.z != location.z) {
				//找到了
				return { 1,{truelocation,truechunk} };
			}
		}
	}
	return { 0,{{-1,-1,-1},{-1,-1,-1}} };
}
pair<bool, bool> lightblock_at(XYZ location, XYZ chunk, XYZ &lastlocation, XYZ &lastchunk) {//AI生成：直接高亮指定方块，与放置共用同一次射线检测结果，保证高亮和放置一致
	int len = chunks[long(chunk.x)][long(chunk.y)][long(chunk.z)].blocks[long(location.x)][long(location.y)][long(location.z)].block_cubes.size();
	for (int i = 0; i < len; i++) {
		int color = chunks[long(chunk.x)][long(chunk.y)][long(chunk.z)].blocks[long(location.x)][long(location.y)][long(location.z)].block_cubes[i].color;
		int r_, g_, b_;
		r_ = GetRValue(color);
		g_ = GetGValue(color);
		b_ = GetBValue(color);
		r_ += lightblock_num;
		g_ += lightblock_num;
		b_ += lightblock_num;
		chunks[long(chunk.x)][long(chunk.y)][long(chunk.z)].blocks[long(location.x)][long(location.y)][long(location.z)].block_cubes[i].color = RGB(r_, g_, b_);
		chunks[long(chunk.x)][long(chunk.y)][long(chunk.z)].blocks[long(location.x)][long(location.y)][long(location.z)].block_cubes[i].shendu -= lightblock_num;
	}
	if (chunk == lastchunk && location == lastlocation) {
		return { 1,0 };
	}
	lastchunk = chunk;
	lastlocation = location;
	return { 1,1 };
}
void unlightblock_straight(XYZ location, XYZ chunk, bool get_this = 1, double xuanzhuanx = 0, double xuanzhuany = 0) {//get_this用法看上一个函数的注释
	pair<bool, pair<XYZ, XYZ>>now;
	now = getblock_straight(location, chunk, get_this, xuanzhuanx, xuanzhuany);
	if (now.first == 1) {
		int len = chunks[long(now.second.second.x)][long(now.second.second.y)][long(now.second.second.z)].blocks[long(now.second.first.x)][long(now.second.first.y)][long(now.second.first.z)].block_cubes.size();
		for (int i = 0; i < len; i++) {
			int color = chunks[long(now.second.second.x)][long(now.second.second.y)][long(now.second.second.z)].blocks[long(now.second.first.x)][long(now.second.first.y)][long(now.second.first.z)].block_cubes[i].color;
			int r_, g_, b_;
			r_ = GetRValue(color);
			g_ = GetGValue(color);
			b_ = GetBValue(color);
			r_ -= lightblock_num;
			g_ -= lightblock_num;
			b_ -= lightblock_num;
			chunks[long(now.second.second.x)][long(now.second.second.y)][long(now.second.second.z)].blocks[long(now.second.first.x)][long(now.second.first.y)][long(now.second.first.z)].block_cubes[i].color = RGB(r_, g_, b_);
			chunks[long(now.second.second.x)][long(now.second.second.y)][long(now.second.second.z)].blocks[long(now.second.first.x)][long(now.second.first.y)][long(now.second.first.z)].block_cubes[i].shendu += lightblock_num;
		}
	}
}
//AI生成开始：更好的setblock（类似我的世界）
//从眼睛出发沿视线做网格步进（DDA），找到准星指向的第一个实心方块：
//  返回值：放置格{location,chunk}，first=0表示该处不能放置（出界或压到玩家）
//  hit_location/hit_chunk：命中的方块（供高亮使用，即使不能放置也会被记录）
pair<bool, pair<XYZ, XYZ>> get_setblock_target(XYZ location, XYZ chunk, double xuanzhuanx, double xuanzhuany, XYZ &hit_location, XYZ &hit_chunk) {
	//转成全局连续网格坐标（单位：格），玩家跨区块时也能正确步进
	double gx = chunk.x * worldX + location.x;
	double gy = chunk.y * worldY + location.y;
	double gz = chunk.z * worldZ + location.z;
	XYZ d;
	d.x = sin(xuanzhuanx);
	d.y = cos(xuanzhuanx) * sin(xuanzhuany);
	d.z = cos(xuanzhuanx) * cos(xuanzhuany);
	int cx = (int)floor(gx), cy = (int)floor(gy), cz = (int)floor(gz);//视线起点所在格
	int stepx = d.x > 0 ? 1 : -1, stepy = d.y > 0 ? 1 : -1, stepz = d.z > 0 ? 1 : -1;
	//各轴到达下一个格边界的射线参数t，以及穿过一格所需的t增量
	double tmaxx = d.x == 0 ? 1e18 : (stepx > 0 ? floor(gx) + 1 - gx : gx - floor(gx)) / fabs(d.x);
	double tmaxy = d.y == 0 ? 1e18 : (stepy > 0 ? floor(gy) + 1 - gy : gy - floor(gy)) / fabs(d.y);
	double tmaxz = d.z == 0 ? 1e18 : (stepz > 0 ? floor(gz) + 1 - gz : gz - floor(gz)) / fabs(d.z);
	double tdeltax = d.x == 0 ? 1e18 : 1.0 / fabs(d.x);
	double tdeltay = d.y == 0 ? 1e18 : 1.0 / fabs(d.y);
	double tdeltaz = d.z == 0 ? 1e18 : 1.0 / fabs(d.z);
	int fx = 0, fy = 0, fz = 0;//进入当前格时穿过的面（指向当前格外侧的方向）
	while (1) {
		if (cx < 0 || cx >= chunkX * worldX || cy < 0 || cy >= chunkY * worldY || cz < 0 || cz >= chunkZ * worldZ) {
			break;//走出世界范围
		}
		if (chunks[cx / worldX][cy / worldY][cz / worldZ].blocks[cx % worldX][cy % worldY][cz % worldZ].id != air) {//当前格是实心方块
			hit_location = { (double)(cx % worldX),(double)(cy % worldY),(double)(cz % worldZ) };//记录命中的方块，供高亮使用
			hit_chunk = { (double)(cx / worldX),(double)(cy / worldY),(double)(cz / worldZ) };
			if (fx == 0 && fy == 0 && fz == 0) {
				return { 0,{{-1,-1,-1},{-1,-1,-1}} };//起点就在方块里，找不到可放置面
			}
			int px = cx + fx, py = cy + fy, pz = cz + fz;//命中面外侧的那一格
			if (px < 0 || px >= chunkX * worldX || py < 0 || py >= chunkY * worldY || pz < 0 || pz >= chunkZ * worldZ) {
				return { 0,{{-1,-1,-1},{-1,-1,-1}} };
			}
			//不允许把方块放进玩家身体占据的格子里（x是竖直方向，身体占 x-playertall 到 x+1）
			int ex = (int)floor(gx), ey = (int)floor(gy), ez = (int)floor(gz);
			for (int body = -playertall; body <= 1; body++) {
				if (px == ex + body && py == ey && pz == ez) {
					return { 0,{{-1,-1,-1},{-1,-1,-1}} };
				}
			}
			XYZ res_location = { (double)(px % worldX),(double)(py % worldY),(double)(pz % worldZ) };
			XYZ res_chunk = { (double)(px / worldX),(double)(py / worldY),(double)(pz / worldZ) };
			return { 1,{res_location,res_chunk} };
		}
		//步进：走t最小的那个轴，进入下一格
		if (tmaxx <= tmaxy && tmaxx <= tmaxz) {
			cx += stepx;
			tmaxx += tdeltax;
			fx = -stepx; fy = 0; fz = 0;
		}
		else if (tmaxy <= tmaxz) {
			cy += stepy;
			tmaxy += tdeltay;
			fy = -stepy; fx = 0; fz = 0;
		}
		else {
			cz += stepz;
			tmaxz += tdeltaz;
			fz = -stepz; fx = 0; fy = 0;
		}
	}
	return { 0,{{-1,-1,-1},{-1,-1,-1}} };
}
//把方块直接放到指定格，成功返回1
bool setblock(XYZ location, XYZ chunk, block_C block) {
	if (location.x < 0 || location.x >= worldX || location.y < 0 || location.y >= worldY || location.z < 0 || location.z >= worldZ) {
		return 0;
	}
	chunks[long(chunk.x)][long(chunk.y)][long(chunk.z)].blocks[long(location.x)][long(location.y)][long(location.z)] = block;
	return 1;
}
//AI生成结束
double GetCurrentMemoryUsageGB() {//AI+人工修改
	PROCESS_MEMORY_COUNTERS pmc;
	// 获取当前进程句柄 GetCurrentProcess()
	if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
		// WorkingSetSize 单位是字节 (Byte)
		return static_cast<double>(pmc.WorkingSetSize) / (1024.0 * 1024.0*1024.0);
	}
	return 0.0;
}
void check() {//AI+人工修改，计算剩余运行内存，如果不够一个GB，就强制结束，如果不够两个GB，但是大于一个GB，则询问
	MEMORYSTATUSEX mem;
	mem.dwLength = sizeof(mem);
	GlobalMemoryStatusEx(&mem);
	double now = 1.0*mem.ullAvailPhys / 1024.0 / 1024.0 / 1024.0;
	cout << "您的设备总运行内存" << mem.ullTotalPhys / 1024.0 / 1024.0 / 1024.0 << "GB，现在剩余" << now << "GB" << "，程序已用" << GetCurrentMemoryUsageGB() << "GB\n";
	if (now < 1.0) {
		cout << "您的剩余运行内存不足1GB，可能无法正常游玩，为了保证您的游戏体验，程序将会退出！\n";
		leave();
	}
	else if (now < 2.0) {
		cout << "您的剩余运行内存不足2GB，可能无法正常游玩，为了保证您的游戏体验，您是否要退出？（y键：退出，n键：不退出）\n";
		while (1) {
			if (keydown('Y')) {
				leave();
			}
			else if (keydown('N')) {
				break;
			}
		}
	}
	else {
		cout << "一切正常！\n";
	}
}
void set_map() {
	for (int i = 0; i < chunkX; i++) {
		for (int j = 0; j < chunkY; j++) {
			for (int k = 0; k < chunkZ; k++) {
				//先全部空气
				for (int ii = 0; ii < worldX; ii++) {
					for (int jj = 0; jj < worldY; jj++) {
						for (int kk = 0; kk < worldZ; kk++) {
							chunks[i][j][k].blocks[ii][jj][kk] = blocks[air];
						}
					}
				}
				if (i <= 1) {//地下
					for (int ii = 0; ii < worldX; ii++) {
						for (int jj = 0; jj < worldY; jj++) {
							for (int kk = 0; kk < worldZ; kk++) {
								int rd = rand() % 101;
								if (rd <= 100) {//石头
									chunks[i][j][k].blocks[ii][jj][kk] = blocks[stone];
								}
							}
						}
					}
				}
				else if (i == 2) {//平原
				   //统一铺泥土
					for (int jj = 0; jj < worldY; jj++) {
						for (int kk = 0; kk < worldZ; kk++) {
							chunks[i][j][k].blocks[0][jj][kk] = blocks[dirt];
						}
					}
					//随机铺泥土
					for (int ii = 1; ii < 3; ii++) {
						for (int jj = 0; jj < worldY; jj++) {
							for (int kk = 0; kk < worldZ; kk++) {
								int rd = rand() % (ii + 1);
								if (rd == 1 && chunks[i][j][k].blocks[ii - 1][jj][kk].id == dirt) {//铺泥土
									chunks[i][j][k].blocks[ii][jj][kk] = blocks[dirt];
								}
							}
						}
					}
				}
			}
		}
	}
}
void prepare_sky() {//准备天空，主要借助AI
	loadimage(&sky_picture, "sky.png");
	// 创建一个新的OpenGL纹理
	glGenTextures(1, &sky_texture);
	glBindTexture(GL_TEXTURE_2D, sky_texture);
	// 纹理过滤
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	// 左右循环，允许纹理坐标超过0~1
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);

	// 上下不循环
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
	//映射纹理
	int w = sky_picture.getwidth();
	int h = sky_picture.getheight();

	DWORD* src = GetImageBuffer(&sky_picture);
	BYTE* rgba = new BYTE[w * h * 4];

	for (int j = 0; j < w * h; j++) {
		rgba[j * 4 + 0] = GetBValue(src[j]);
		rgba[j * 4 + 1] = GetGValue(src[j]);
		rgba[j * 4 + 2] = GetRValue(src[j]);
		rgba[j * 4 + 3] = 255;
	}

	glTexImage2D(
		GL_TEXTURE_2D,
		0,
		GL_RGBA,
		w,
		h,
		0,
		GL_RGBA,
		GL_UNSIGNED_BYTE,
		rgba
	);

	delete[] rgba;
}
void draw_sky() {//AI
	glDisable(GL_DEPTH_TEST);

	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, sky_texture);

	// 防止之前绘制方块时留下的颜色影响天空
	glColor3ub(210, 210, 210);

	// 图片尺寸
	const double W = sky_picture.getwidth();
	const double H = sky_picture.getheight();

	// 当前屏幕需要显示的区域大小
	double showW = stdX;
	double showH = stdY;

	// 图片中心位置
	double centerV = 0.5 - xuanzhuanx / 6.28;
	double centerU = 0.5 + xuanzhuany / 6.28;

	// 将屏幕大小换算成纹理坐标范围
	double zoom = 0.5;

	double du = showW * zoom / W;
	double dv = showH * zoom / H;

	double u0 = centerU - du / 2;
	double u1 = centerU + du / 2;

	double v0 = centerV - dv / 2;
	double v1 = centerV + dv / 2;

	glBegin(GL_QUADS);

	glTexCoord2d(u0, v0);
	glVertex2d(0, 0);

	glTexCoord2d(u1, v0);
	glVertex2d(stdX, 0);

	glTexCoord2d(u1, v1);
	glVertex2d(stdX, stdY);

	glTexCoord2d(u0, v1);
	glVertex2d(0, stdY);

	glEnd();

	//glDisable(GL_TEXTURE_2D);
	//glEnable(GL_DEPTH_TEST);
}
void prepare() {
	prepare_sky();
	//以下部分RGB均由AI生成
	//初始化blocks_picture_id
	memset(blocks_picture_id, -1, sizeof(blocks_picture_id));
	//泥土方块
	blocks_picture_id[dirt][0] = 4;//前
	blocks_picture_id[dirt][1] = 4;//后
	blocks_picture_id[dirt][2] = 5;//上
	blocks_picture_id[dirt][3] = 6;//下
	blocks_picture_id[dirt][4] = 7;//左
	blocks_picture_id[dirt][5] = 7;//右
	//木头方块
	blocks_picture_id[wood][0] = 9;
	blocks_picture_id[wood][1] = 9;
	blocks_picture_id[wood][2] = 10;
	blocks_picture_id[wood][3] = 10;
	blocks_picture_id[wood][4] = 11;
	blocks_picture_id[wood][5] = 11;
	//石头方块
	blocks_picture_id[stone][0] = 13;
	blocks_picture_id[stone][1] = 13;
	blocks_picture_id[stone][2] = 13;
	blocks_picture_id[stone][3] = 13;
	blocks_picture_id[stone][4] = 13;
	blocks_picture_id[stone][5] = 13;
	//树叶方块
	blocks_picture_id[leaf_block][0] = 14;
	blocks_picture_id[leaf_block][1] = 14;
	blocks_picture_id[leaf_block][2] = 14;
	blocks_picture_id[leaf_block][3] = 14;
	blocks_picture_id[leaf_block][4] = 14;
	blocks_picture_id[leaf_block][5] = 14;
	//初始化方块
	blocks[0].set("air", 0, pictureid_item_air, 5, 5, 99999, 0, 0, 0, 0, 0, 0, 0, 0);
	blocks[1].set("dirt", 1, pictureid_item_dirt, 5, 5, 2000);
	blocks[1].block_cubes.push_back({ {50,50,50},{1,1,1,1,1,1},RGB(125,125,80),100,100,100,get_array_6(blocks_picture_id[dirt]) });
	blocks[2].set("stone", 2, pictureid_item_stone, 5, 5, 10000);
	blocks[2].block_cubes.push_back({ {50,50,50},{1,1,1,1,1,1},RGB(120, 120, 120),100,100,100,get_array_6(blocks_picture_id[stone]) });
	blocks[3].set("wood", 3, pictureid_item_wood, 5, 5, 5000);
	blocks[3].block_cubes.push_back({ {50,50,50},{1,1,1,1,1,1},RGB(180,150,80),100,100,100,get_array_6(blocks_picture_id[wood]) });
	blocks[4].set("leaf_block", 4, pictureid_item_leaf_block, 5, 5, 500);
	blocks[4].block_cubes.push_back({ {50,50,50},{1,1,1,1,1,1},RGB(150,210,70),100,100,100,get_array_6(blocks_picture_id[leaf_block]) });
	//初始化贴图
	loadimage(&pictures[pictureid_mouse], _T("mouse.png"));
	//物品贴图
	loadimage(&pictures[pictureid_item_air], _T("pic_items/air_block.png"));
	loadimage(&pictures[pictureid_item_dirt], _T("pic_items/dirt_block.png"));
	loadimage(&pictures[pictureid_item_stone], _T("pic_items/stone_block.png"));
	loadimage(&pictures[pictureid_item_wood], _T("pic_items/wood.png"));
	loadimage(&pictures[pictureid_item_leaf_block], _T("pic_items/leaf_block.png"));
	//方块贴图
	//泥土的所有贴图
	loadimage(&pictures[blocks_picture_id[dirt][0]], _T("pic_blocks/dirt_block/front_back.png"));
	loadimage(&pictures[blocks_picture_id[dirt][1]], _T("pic_blocks/dirt_block/front_back.png"));
	loadimage(&pictures[blocks_picture_id[dirt][4]], _T("pic_blocks/dirt_block/left_right.png"));
	loadimage(&pictures[blocks_picture_id[dirt][5]], _T("pic_blocks/dirt_block/left_right.png"));
	loadimage(&pictures[blocks_picture_id[dirt][2]], _T("pic_blocks/dirt_block/up.png"));
	loadimage(&pictures[blocks_picture_id[dirt][3]], _T("pic_blocks/dirt_block/down.png"));
	//木头方块的所有贴图
	loadimage(&pictures[blocks_picture_id[wood][0]], _T("pic_blocks/wood_block/front_back.png"));
	loadimage(&pictures[blocks_picture_id[wood][1]], _T("pic_blocks/wood_block/front_back.png"));
	loadimage(&pictures[blocks_picture_id[wood][4]], _T("pic_blocks/wood_block/left_right.png"));
	loadimage(&pictures[blocks_picture_id[wood][5]], _T("pic_blocks/wood_block/left_right.png"));
	loadimage(&pictures[blocks_picture_id[wood][2]], _T("pic_blocks/wood_block/up_down.png"));
	loadimage(&pictures[blocks_picture_id[wood][3]], _T("pic_blocks/wood_block/up_down.png"));
	//石头方块的所有贴图
	loadimage(&pictures[blocks_picture_id[stone][0]], _T("pic_blocks/stone_block/everyside.png"));
	loadimage(&pictures[blocks_picture_id[stone][1]], _T("pic_blocks/stone_block/everyside.png"));
	loadimage(&pictures[blocks_picture_id[stone][4]], _T("pic_blocks/stone_block/everyside.png"));
	loadimage(&pictures[blocks_picture_id[stone][5]], _T("pic_blocks/stone_block/everyside.png"));
	loadimage(&pictures[blocks_picture_id[stone][2]], _T("pic_blocks/stone_block/everyside.png"));
	loadimage(&pictures[blocks_picture_id[stone][3]], _T("pic_blocks/stone_block/everyside.png"));
	//树叶方块的所有贴图
	loadimage(&pictures[blocks_picture_id[leaf_block][0]], _T("pic_blocks/leaf_block/everyside.png"));
	loadimage(&pictures[blocks_picture_id[leaf_block][1]], _T("pic_blocks/leaf_block/everyside.png"));
	loadimage(&pictures[blocks_picture_id[leaf_block][4]], _T("pic_blocks/leaf_block/everyside.png"));
	loadimage(&pictures[blocks_picture_id[leaf_block][5]], _T("pic_blocks/leaf_block/everyside.png"));
	loadimage(&pictures[blocks_picture_id[leaf_block][2]], _T("pic_blocks/leaf_block/everyside.png"));
	loadimage(&pictures[blocks_picture_id[leaf_block][3]], _T("pic_blocks/leaf_block/everyside.png"));
	//映射图片到纹理,AI
	glGenTextures(picturecnt, textures);

	for (int i = 0; i < picturecnt; i++) {
		glBindTexture(GL_TEXTURE_2D, textures[i]);

		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

		int w = pictures[i].getwidth();
		int h = pictures[i].getheight();

		DWORD* src = GetImageBuffer(&pictures[i]);

		// 创建RGBA临时缓冲区
		BYTE* rgba = new BYTE[w * h * 4];

		for (int j = 0; j < w * h; j++) {
			rgba[j * 4 + 0] = GetBValue(src[j]); // R
			rgba[j * 4 + 1] = GetGValue(src[j]); // G
			rgba[j * 4 + 2] = GetRValue(src[j]); // B
			rgba[j * 4 + 3] = 255;               // A
		}

		glTexImage2D(
			GL_TEXTURE_2D,
			0,
			GL_RGBA,
			w,
			h,
			0,
			GL_RGBA,
			GL_UNSIGNED_BYTE,
			rgba
		);

		delete[] rgba;
	}
}

void draw_progress_bar(XY start_, XY end_, int B, int color, int fillcolor) {
	POINT p[4] = {
		{start_.y, start_.x},
		{end_.y, end_.x},
		{end_.y, end_.x + B},
		{start_.y, start_.x + B}
	};
	setcolor(color);
	setfillcolor(fillcolor);
	fillpolygon(p, 4);
}

void putimage_bigger(int a, int b, XY place, int pic_id) {
	int w, h;
	w = pictures[pic_id].getwidth();
	h = pictures[pic_id].getheight();
	for (int i = 0, ii = place.x; i < w; i++, ii += a) {
		for (int j = 0, jj = place.y; j < h; j++, jj += b) {
			DWORD color = get_pic(pic_id, i, j);
			if (color == -1) {
				continue;
			}
			setcolor(color);
			setfillcolor(color);
			POINT p[4] = {
				{ii,jj},
				{ii + a,jj},
				{ii + a,jj + b},
				{ii,jj + b}
			};
			fillpolygon(p, 4);
		}
	}
}
void choose_thing() {//创造背包
	SetWorkingImage(nullptr);
	FlushBatchDraw();
	cleardevice();
	FlushMouseMsgBuffer();
	setcolor(WHITE);
	setfillcolor(WHITE);
	XY things[thingcnt];
	int hang = 0;
	XY temp = { 200,200 };
	for (int i = 0; i < thingcnt; i++) {
		things[i] = temp;
		temp.y += 100;
		if (temp.y >= 700) {
			temp.x += 100;
			temp.y = 200;
		}
	}
	XY mouseXY = { 0,0 };
	item_C onmouse_thing;
	onmouse_thing.id = -1;//AI生成：初始化为空手状态，否则id默认是0(空气)，一进背包鼠标上就会粘着一个空气物品
	//AI生成：hand是全局数组，元素id默认是0(空气)，第一次打开背包时统一初始化为-1(空格)；只初始化一次，避免再次打开时丢失已放好的物品
	static bool hand_inited = 0;
	if (!hand_inited) {
		for (int i = 0; i < 5; i++) {
			for (int j = 0; j < 5; j++) {
				hand[i][j].id = -1;
			}
		}
		memset(hand_hasitem, 0, sizeof(hand_hasitem));
		hand_inited = 1;
	}
	while (1) {

		if (keydown('F')) {
			check_foreground_window();
		}
		check_leave();
		//模拟鼠标系统
		POINT p;
		GetCursorPos(&p);
		if (mouseXY.x - (mid.x - p.x) >= 0 && mouseXY.x - (mid.x - p.x) <= stdX && mouseXY.y - (mid.y - p.y) >= 0 && mouseXY.y - (mid.y - p.y) <= stdY) {
			mouseXY.x -= mid.x - p.x;
			mouseXY.y -= mid.y - p.y;
		}
		SetCursorPos(mid.y, mid.x);
		//AI生成开始：一帧只在这里统一读取一次鼠标消息
		//原来在物品列表、手上格子、退出按钮三处分别调用mousedown()，而每次调用都会取走一条消息，
		//一次点击只产生一条消息，于是点击经常被别的判断抢走，表现为点了没反应、误拿误放或一次点击处理多遍
		bool click = 0;
		int wheel = 0;
		while (MouseHit()) {
			MOUSEMSG msg = GetMouseMsg();
			if (msg.uMsg == left_mouse) {
				click = 1;
			}
			else if (msg.uMsg == mouse_wheel) {
				wheel += msg.wheel;
			}
		}
		//处理滚轮
		hang -= wheel;
		//AI生成结束
		//画创造背包物品（绘制与点击分离，点击在后面统一处理）
		for (int i = 0; i < thingcnt; i++) {
			putimage(things[i].y, things[i].x + hang / 10, &pictures[blocks[i].item.pictureid], SRCPAINT);
		}
		//画手上物品UI
		for (int i = 100; i <= 225; i += 25) {//横线
			line(0, i, 125, i);
		}
		for (int j = 0; j <= 125; j += 25) {//竖线
			line(j, 100, j, 225);
		}
		////test
		////hand[0][0] = blocks[dirt].item;
		//画手上物品
		for (int i = 0; i < 5; i++) {
			for (int j = 0; j < 5; j++) {
				if (hand[i][j].id != -1) {
					putimage_bigger(hand[i][j].item_a / 1.5, hand[i][j].item_b / 1.5, { i * 25, j * 25 + 100 }, hand[i][j].pictureid);
				}
			}
		}
		setcolor(WHITE);
		setfillcolor(WHITE);
		//画UI
		outtextxy(10, 10, "创造背包：");
		outtextxy(10, 50, "X");
		//AI生成开始：重写点击处理
		//修复原代码的问题：
		//1.判断条件与注释相反，鼠标上有物品时点到格子里的物品，原物品会直接丢失（没有交换）
		//2.交换时先改状态再检查，放不下时hasitem已被清空、物品已被覆盖，状态被破坏
		//3.检查重叠时 jj<=temp.item_b 漏写了 j+，检查范围错误
		//4.即使重叠也会执行 hand[i][j]=temp，物品能穿透重叠放下去
		//5.放下后鼠标上的物品不清空，可以无限复制
		//现在的规则：先验证再修改，任何一步放不下就保持原状
		if (click) {
			//X按钮退出（优先级最高）
			if (in_fanwei(mouseXY, { 0,40 }, { 20,60 })) {
				FlushBatchDraw();
				cleardevice();
				//push_shift();
				SetWorkingImage(&UI);
				return;
			}
			//点击创造背包物品列表：空手时拿起，手上已有物品时放回列表
			for (int i = 0; i < thingcnt; i++) {
				if (in_fanwei(mouseXY, { things[i].y - 50,things[i].x + hang / 10 - 50 }, { things[i].y + 50,things[i].x + hang / 10 + 50 })) {
					if (onmouse_thing.id == -1) {
						onmouse_thing = blocks[i].item;
					}
					else {
						onmouse_thing.id = -1;
					}
					break;
				}
			}
			//找鼠标点中的是手上5x5面板的哪一格（i为列，j为行）
			int click_i = -1, click_j = -1;
			for (int i = 0; i < 5; i++) {
				for (int j = 0; j < 5; j++) {
					if (in_fanwei(mouseXY, { i * 25 - 12,j * 25 + 100 - 12 }, { i * 25 + 12,j * 25 + 100 + 12 })) {
						click_i = i;
						click_j = j;
					}
				}
			}
			if (click_i != -1) {
				//找被点中物品的锚点：物品只存在左上角锚点格里，覆盖到的其他格子只在hand_hasitem里标记
				int anchor_i = -1, anchor_j = -1;
				if (hand[click_i][click_j].id != -1) {
					anchor_i = click_i;
					anchor_j = click_j;
				}
				else {
					for (int i = 0; i < 5; i++) {
						for (int j = 0; j < 5; j++) {
							if (hand[i][j].id != -1 && i <= click_i && click_i < i + hand[i][j].item_a && j <= click_j && click_j < j + hand[i][j].item_b) {//AI生成：占用区间统一为半开区间[锚点,锚点+占格数)，末尾用<，否则点到物品外侧一格也会误判点中
								anchor_i = i;
								anchor_j = j;
							}
						}
					}
				}
				if (anchor_i != -1) {
					//点中的格子上有物品
					item_C old = hand[anchor_i][anchor_j];
					if (onmouse_thing.id == -1) {
						//空手：把格子里的物品拿到鼠标上
						for (int ii = anchor_i; ii < anchor_i + old.item_a; ii++) {
							for (int jj = anchor_j; jj < anchor_j + old.item_b; jj++) {
								hand_hasitem[ii][jj] = 0;
							}
						}
						hand[anchor_i][anchor_j].id = -1;
						onmouse_thing = old;
					}
					else {
						//鼠标上有物品：尝试交换。先检查新物品能否放下，旧物品自身占的格子不算冲突
						bool can = 1;
						//AI生成：物品占item_a格，合法终点是锚点+item_a<=5，故越界判断用>5；原来用>=5导致5格物品在(0,0)也放不下
						if (anchor_i + onmouse_thing.item_a > 5 || anchor_j + onmouse_thing.item_b > 5) {
							can = 0;
						}
						if (can) {
							for (int ii = anchor_i; ii < anchor_i + onmouse_thing.item_a; ii++) {
								for (int jj = anchor_j; jj < anchor_j + onmouse_thing.item_b; jj++) {
									bool in_old = (anchor_i <= ii && ii < anchor_i + old.item_a && anchor_j <= jj && jj < anchor_j + old.item_b);//AI生成：旧物品占用区间也是半开区间，末尾用<
									if (hand_hasitem[ii][jj] == 1 && !in_old) {
										can = 0;
									}
								}
							}
						}
						if (can) {
							//先取下旧物品
							for (int ii = anchor_i; ii < anchor_i + old.item_a; ii++) {
								for (int jj = anchor_j; jj < anchor_j + old.item_b; jj++) {
									hand_hasitem[ii][jj] = 0;
								}
							}
							//放下鼠标上的物品
							hand[anchor_i][anchor_j] = onmouse_thing;
							for (int ii = anchor_i; ii < anchor_i + onmouse_thing.item_a; ii++) {
								for (int jj = anchor_j; jj < anchor_j + onmouse_thing.item_b; jj++) {
									hand_hasitem[ii][jj] = 1;
								}
							}
							//旧物品换到鼠标上
							onmouse_thing = old;
						}
					}
				}
				else {
					//点中的是空格，鼠标上有物品时才尝试放下
					if (onmouse_thing.id != -1) {
						bool can = 1;
						//AI生成：越界判断用>5，理由同交换处，否则5格物品连(0,0)空格都放不进
						if (click_i + onmouse_thing.item_a > 5 || click_j + onmouse_thing.item_b > 5) {
							can = 0;
						}
						if (can) {
							for (int ii = click_i; ii < click_i + onmouse_thing.item_a; ii++) {
								for (int jj = click_j; jj < click_j + onmouse_thing.item_b; jj++) {
									if (hand_hasitem[ii][jj] == 1) {
										can = 0;
									}
								}
							}
						}
						if (can) {
							hand[click_i][click_j] = onmouse_thing;
							for (int ii = click_i; ii < click_i + onmouse_thing.item_a; ii++) {
								for (int jj = click_j; jj < click_j + onmouse_thing.item_b; jj++) {
									hand_hasitem[ii][jj] = 1;
								}
							}
							onmouse_thing.id = -1;//AI生成：放下后清空鼠标，防止同一物品被无限复制
						}
					}
				}
			}
		}
		//AI生成结束
		//画鼠标上的物品（在点击处理之后绘制，本帧拿起/交换的结果本帧就能看到）
		if (onmouse_thing.id != -1) {
			putimage(mouseXY.x, mouseXY.y, &pictures[blocks[onmouse_thing.id].item.pictureid], SRCPAINT);
		}
		//画模拟鼠标
		putimage(mouseXY.x, mouseXY.y, &pictures[pictureid_mouse], SRCPAINT);
		Sleep(10);
		FlushBatchDraw();
		cleardevice();
	}
	SetWorkingImage(&UI);
}
bool vis[chunkX][chunkY][chunkZ][worldX][worldY][worldZ] = { 0 };
void start() {
	prepare();
	set_map();
	//setbkcolor(RGB(50, 50, 50));
	
	double last_xuanzhuanx = xuanzhuanx + 1, last_xuanzhuany = xuanzhuany + 1;
	XYZ last_playerlocation = playerlocation;
	last_playerlocation.x++;
	last_playerlocation.y++;
	last_playerlocation.z++;
	XYZ last_playerchunk = playerchunk;
	last_playerchunk.x++;
	last_playerchunk.y++;
	last_playerchunk.z++;
	bool changed = 1;
	XYZ last_lightblocklocation = { -1,-1,-1 };
	XYZ last_lightblockchunk = { -1,-1,-1 };
	camera = { 0,0,0 };
	int fall_ = 0;
	//隐藏鼠标，AI
	ShowCursor(FALSE);
	//while (ShowCursor(FALSE) >= 0);
	hwnd = GetHWnd();
	FlushMouseMsgBuffer();
	XYZ Setblock_location = { 0,0,0 };
	XYZ Setblock_chunk = { 0,0,0 };
	//不知为何，鼠标中键被检测为右键
	bool press_left = 0;
	bool press_right = 0;
	int wheel_num = 0;
	int last_clock = -1;
	bool pressed_left = 0;
	bool pressed_right = 0;
	SetWorkingImage(&UI);
	while (1) {
		press_left = keydown(left_mouse);
		if (press_left == 0) {
			pressed_left = 0;
		}
		else {
			if (pressed_left == 1) {
				press_left = 0;
			}
			pressed_left = 1;
		}
		press_right = keydown(right_mouse);
		if (press_right == 0) {
			pressed_right = 0;
		}
		else {
			if (pressed_right == 1) {
				press_right = 0;
			}
			pressed_right = 1;
		}
		wheel_num = keydown(mouse_wheel);
		cubecnt = 0;
		if (keydown('F')) {
			check_foreground_window();
		}
		//AI生成：一次射线检测同时算出"将要放置方块的位置"和"准星命中的方块"，放置和高亮共用，保证两者一致
		pair<bool, pair<XYZ, XYZ>>Setblock;
		XYZ hit_location = { -1,-1,-1 }, hit_chunk = { -1,-1,-1 };
		Setblock = get_setblock_target(playerlocation, playerchunk, xuanzhuanx, xuanzhuany, hit_location, hit_chunk);
		Setblock_location = Setblock.second.first;
		Setblock_chunk = Setblock.second.second;
		//检查方块放置点是否合法
		XYZ false_setblock_location = Setblock_location;
		false_setblock_location.x += worldX * (playerchunk.x - Setblock_chunk.x)*-1;
		false_setblock_location.y += worldY * (playerchunk.y - Setblock_chunk.y)*-1;
		false_setblock_location.z += worldZ * (playerchunk.z - Setblock_chunk.z)*-1;
		if (sqrt(point_distance(playerlocation, false_setblock_location)) > mostfar) {
			hit_chunk.x = -1;
			Setblock.first = 0;
		}
		//画中心点
		setcolor(WHITE);
		circle(mid.y, mid.x, 4);
		//方块高亮：直接高亮准星命中的方块（就是放置位置贴着的那一块）
		pair<bool, bool> canlightblock = { 0,0 };
		if (hit_chunk.x != -1) {
			canlightblock = lightblock_at(hit_location, hit_chunk, last_lightblocklocation, last_lightblockchunk);
		}
		changed = canlightblock.second;
		if (1||changed || xuanzhuanx != last_xuanzhuanx || xuanzhuany != last_xuanzhuany || last_playerlocation.x != playerlocation.x || last_playerlocation.y != playerlocation.y || last_playerlocation.z != playerlocation.z || last_playerchunk.x != playerchunk.x || last_playerchunk.y != playerchunk.y || last_playerchunk.z != playerchunk.z) {
			//预处理
			DWORD* pixels = GetImageBuffer(&UI);

			for (int i = 0; i < stdX * stdY; i++) {
				BYTE r = GetRValue(pixels[i]);
				BYTE g = GetGValue(pixels[i]);
				BYTE b = GetBValue(pixels[i]);

				if (r == 0 && g == 0 && b == 0) {
					pixels[i] = 0x00000000;  // Alpha设为0
				}
				else {
					pixels[i] |= 0xFF000000;  // Alpha设为255
				}
			}
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			// 绘制 EasyX UI
			
			glEnable(GL_TEXTURE_2D);
			glBindTexture(GL_TEXTURE_2D, UItexture);
			glColor3ub(255, 255, 255);

			// 更新 UI 纹理
			glTexSubImage2D(
				GL_TEXTURE_2D,
				0,
				0, 0,
				stdX, stdY,
				GL_RGBA,
				GL_UNSIGNED_BYTE,
				GetImageBuffer(&UI)
			);

			// 绘制全屏 UI
			glBegin(GL_QUADS);

			glTexCoord2f(0, 0);
			glVertex2i(0, 0);

			glTexCoord2f(1, 0);
			glVertex2i(stdX, 0);

			glTexCoord2f(1, 1);
			glVertex2i(stdX, stdY);

			glTexCoord2f(0, 1);
			glVertex2i(0, stdY);

			glEnd();

			glDisable(GL_TEXTURE_2D);

			SwapBuffers(hdc);
			Sleep(1);
			glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
			glDisable(GL_BLEND);
			draw_sky();
			//cleardevice();
			//			system("cls");
		}
		if (1||changed || xuanzhuanx != last_xuanzhuanx || xuanzhuany != last_xuanzhuany || last_playerlocation.x != playerlocation.x || last_playerlocation.y != playerlocation.y || last_playerlocation.z != playerlocation.z || last_playerchunk.x != playerchunk.x || last_playerchunk.y != playerchunk.y || last_playerchunk.z != playerchunk.z) {
			//计算cubes
			//广搜
			priority_queue<pair<int, int>>dis;
			queue<pair<XYZ, XYZ>>q;
			memset(vis, 0, sizeof(vis));
			q.push({ playerlocation,playerchunk });
			vis[(int)playerchunk.x][(int)playerchunk.y][(int)playerchunk.z][(int)playerlocation.x][(int)playerlocation.y][(int)playerlocation.z] = 1;
			while ((!q.empty()) && dis.size() <= maxcubecnt) {
				pair<XYZ, XYZ>u = q.front();
				q.pop();
				if (abs(u.second.x - playerchunk.x) > xuanran_far || abs(u.second.y - playerchunk.y) > xuanran_far || abs(u.second.z - playerchunk.z) > xuanran_far) {
					//超出渲染距离，不能渲染
					continue;
				}
				//这个方块是完整方块，有些面可能可以不渲染
				if (chunks[(int)u.second.x][(int)u.second.y][(int)u.second.z].blocks[(int)u.first.x][(int)u.first.y][(int)u.first.z].full) {
					XYZ near_location[6] = {
						get_truelocation({u.first.x,u.first.y,u.first.z - 1},u.second),//前
						get_truelocation({u.first.x,u.first.y,u.first.z + 1},u.second),//后
						get_truelocation({u.first.x + 1,u.first.y,u.first.z},u.second),//上
						get_truelocation({u.first.x - 1,u.first.y,u.first.z},u.second),//下
						get_truelocation({u.first.x,u.first.y - 1,u.first.z},u.second),//左
						get_truelocation({u.first.x,u.first.y + 1,u.first.z},u.second)//右
					};
					XYZ near_chunk[6] = {
						get_truechunk({u.first.x,u.first.y,u.first.z - 1},u.second),//前
						get_truechunk({u.first.x,u.first.y,u.first.z + 1},u.second),//后
						get_truechunk({u.first.x + 1,u.first.y,u.first.z},u.second),//上
						get_truechunk({u.first.x - 1,u.first.y,u.first.z},u.second),//下
						get_truechunk({u.first.x,u.first.y - 1,u.first.z},u.second),//左
						get_truechunk({u.first.x,u.first.y + 1,u.first.z},u.second)//右
					};
					for (int i = 0; i < 6; i++) {
						if (chunks[(int)near_chunk[i].x][(int)near_chunk[i].y][(int)near_chunk[i].z].blocks[(int)near_location[i].x][(int)near_location[i].y][(int)near_location[i].z].full == 1) {
							for (int j = 0; j < chunks[(int)u.second.x][(int)u.second.y][(int)u.second.z].blocks[(int)u.first.x][(int)u.first.y][(int)u.first.z].block_cubes.size(); j++) {
								chunks[(int)u.second.x][(int)u.second.y][(int)u.second.z].blocks[(int)u.first.x][(int)u.first.y][(int)u.first.z].block_cubes[j].face[i] = 0;
							}
						}
						else {
							for (int j = 0; j < chunks[(int)u.second.x][(int)u.second.y][(int)u.second.z].blocks[(int)u.first.x][(int)u.first.y][(int)u.first.z].block_cubes.size(); j++) {
								chunks[(int)u.second.x][(int)u.second.y][(int)u.second.z].blocks[(int)u.first.x][(int)u.first.y][(int)u.first.z].block_cubes[j].face[i] = 1;
							}
						}
					}
				}
				//这个方块可以渲染
				for (int i = 0; i < chunks[(int)u.second.x][(int)u.second.y][(int)u.second.z].blocks[(int)u.first.x][(int)u.first.y][(int)u.first.z].block_cubes.size(); i++) {
					cubecnt++;
					cubes[cubecnt] = chunks[(int)u.second.x][(int)u.second.y][(int)u.second.z].blocks[(int)u.first.x][(int)u.first.y][(int)u.first.z].block_cubes[i];
					XYZ true_player = { playerlocation.x + playerchunk.x*worldX,playerlocation.y + playerchunk.y*worldY,playerlocation.z + playerchunk.z*worldZ };
					XYZ true_cube = { u.first.x + u.second.x*worldX,u.first.y + u.second.y*worldY,u.first.z + u.second.z*worldZ };
					cubes[cubecnt].location = {//AI
	(true_cube.x - true_player.x) * blocksize - player_pianyi.x,
	(true_cube.y - true_player.y) * blocksize - player_pianyi.y,
	(true_cube.z - true_player.z) * blocksize - player_pianyi.z
					};
					dis.push({ abs(true_cube.x - true_player.x) + abs(true_cube.y - true_player.y) + abs(true_cube.z - true_player.z),cubecnt });
				}
				if (chunks[(int)u.second.x][(int)u.second.y][(int)u.second.z].blocks[(int)u.first.x][(int)u.first.y][(int)u.first.z].full == 0) {
					//不是完整方块，视野可以透过
					for (int i = -1; i <= 1; i++) {
						for (int j = -1; j <= 1; j++) {
							for (int k = -1; k <= 1; k++) {
								XYZ now_location = get_truelocation({ u.first.x + i,u.first.y + j,u.first.z + k }, u.second);
								XYZ now_chunk = get_truechunk({ u.first.x + i,u.first.y + j,u.first.z + k }, u.second);
								if (vis[(int)now_chunk.x][(int)now_chunk.y][(int)now_chunk.z][(int)now_location.x][(int)now_location.y][(int)now_location.z] == 0) {
									vis[(int)now_chunk.x][(int)now_chunk.y][(int)now_chunk.z][(int)now_location.x][(int)now_location.y][(int)now_location.z] = 1;
									q.push({ now_location,now_chunk });
								}
							}
						}
					}
				}
			}
			
			//渲染cubes
			while (!dis.empty()) {
				cube_c temp = cubes[dis.top().second];
				draw_cube(temp.location, temp.a, temp.b, temp.h, temp.color, lightway_, temp.face, temp.picture_id, temp.shendu, xuanzhuanx, xuanzhuany);
				dis.pop();
			}
			//			//检查
			//			check();
		}
		//结束方块高亮
		if (canlightblock.first) {
			//			unlightblock_straight(playerlocation,playerchunk,1,xuanzhuanx,xuanzhuany);
			for (int i = 0; i < chunks[long(last_lightblockchunk.x)][long(last_lightblockchunk.y)][long(last_lightblockchunk.z)].blocks[long(last_lightblocklocation.x)][long(last_lightblocklocation.y)][long(last_lightblocklocation.z)].block_cubes.size(); i++) {
				int r, b, g;
				r = GetRValue(chunks[long(last_lightblockchunk.x)][long(last_lightblockchunk.y)][long(last_lightblockchunk.z)].blocks[long(last_lightblocklocation.x)][long(last_lightblocklocation.y)][long(last_lightblocklocation.z)].block_cubes[i].color);
				b = GetBValue(chunks[long(last_lightblockchunk.x)][long(last_lightblockchunk.y)][long(last_lightblockchunk.z)].blocks[long(last_lightblocklocation.x)][long(last_lightblocklocation.y)][long(last_lightblocklocation.z)].block_cubes[i].color);
				g = GetGValue(chunks[long(last_lightblockchunk.x)][long(last_lightblockchunk.y)][long(last_lightblockchunk.z)].blocks[long(last_lightblocklocation.x)][long(last_lightblocklocation.y)][long(last_lightblocklocation.z)].block_cubes[i].color);
				r -= lightblock_num;
				b -= lightblock_num;
				g -= lightblock_num;
				chunks[long(last_lightblockchunk.x)][long(last_lightblockchunk.y)][long(last_lightblockchunk.z)].blocks[long(last_lightblocklocation.x)][long(last_lightblocklocation.y)][long(last_lightblocklocation.z)].block_cubes[i].shendu += lightblock_num;
				chunks[long(last_lightblockchunk.x)][long(last_lightblockchunk.y)][long(last_lightblockchunk.z)].blocks[long(last_lightblocklocation.x)][long(last_lightblocklocation.y)][long(last_lightblocklocation.z)].block_cubes[i].color = RGB(r, g, b);
			}
		}

		//画血条
		setcolor(RED);
		setfillcolor(RED);
		draw_progress_bar({ 0,0 }, { 0,HP * HP_A }, HP_B, BLACK, RED);
		//fps(100,100)
		setcolor(WHITE);
		if (last_clock != -1) {
			double now = clock() - last_clock;
			double num = 1000.0 / now;

			TCHAR str[100] = {};
			_stprintf_s(str, _T("fps：%.2f"), num);

			outtextxy(100, 100, str);
		}
		last_clock = clock();
		//画坐标(100,70)
		setcolor(WHITE);
		if (1) {//更整齐
			TCHAR output[1001] = { "" };
			_stprintf_s(output,_T("chunk and location: %d %d %d %d %d %d"), (int)playerchunk.x, (int)playerchunk.y, (int)playerchunk.z,(int)playerlocation.x, (int)playerlocation.y, (int)playerlocation.z);
			outtextxy(100, 70, output);
		}
		//画旋转角度(100,60)
		setcolor(WHITE);
		if (1) {//更整齐
			TCHAR output[1001] = { "" };
			_stprintf_s(output, _T("%.2lf %.2lf"), xuanzhuanx,xuanzhuany);
			outtextxy(100, 60, output);
		}
		//特殊键
		if (keydown('P')) {//设置
			setting();
		}
		check_leave();
		//打开背包
		if (keydown('E')) {
			if (gamemode == 0 || gamemode == 2) {
				choose_thing();
			}
		}
		//放置方块：直接放在预览(yes_block)显示的位置
		if (press_right) {
			//放置完整方块：要求5x5手面板恰好被一个物品占满
			bool bol = 1;
			changed = 1;
			if (hand[0][0].id == -1) {
				bol = 0;
			}
			for (int i = 0; i < 5; i++) {
				for (int j = 0; j < 5; j++) {
					if ((hand[i][j].id != -1 && (!(i == 0 && j == 0))) || hand_hasitem[i][j] == 0) {
						bol = 0;
						break;
					}
				}
				if (bol == 0) {
					break;
				}
			}
			if (bol == 1 && Setblock.first) {
				block_C temp;
				temp = blocks[hand[0][0].id];
				temp.item = hand[0][0];
				bool did = setblock(Setblock_location, Setblock_chunk, temp);
				if (did) {
					changed = 1;//AI生成：放置后立即重绘，否则要等移动才会显示新方块
					if (!inf_block) {
						for (int i = 0; i < 5; i++) {
							for (int j = 0; j < 5; j++) {
								hand[i][j].id = -1;
								hand_hasitem[i][j] = 0;
							}
						}
					}
				}
			}
		}
		if (press_left&&fast_destroy&&hit_chunk.x != -1) {//快速破坏方块
			chunks[(int)hit_chunk.x][(int)hit_chunk.y][(int)hit_chunk.z].blocks[(int)hit_location.x][(int)hit_location.y][(int)hit_location.z] = blocks[air];
		}
		//AI，移动
		if (keydown('W')) {
			//			camera.x += sin(xuanzhuanx);
			//camera.y += cos(xuanzhuanx) * sin(xuanzhuany);
			//camera.z += cos(xuanzhuanx) * cos(xuanzhuany);
			camera.y += sin(xuanzhuany)*speed;
			camera.z += cos(xuanzhuany)*speed;
			changed = 1;
		}

		if (keydown('S')) {
			//			camera.x -= sin(xuanzhuanx);
			//camera.y -= cos(xuanzhuanx) * sin(xuanzhuany);
			//camera.z -= cos(xuanzhuanx) * cos(xuanzhuany);
			camera.y -= sin(xuanzhuany)*speed;
			camera.z -= cos(xuanzhuany)*speed;
			changed = 1;
		}

		if (keydown('A')) {
			camera.y -= cos(xuanzhuany) * speed;
			camera.z += sin(xuanzhuany) * speed;
			changed = 1;
		}

		if (keydown('D')) {
			camera.y += cos(xuanzhuany) * speed;
			camera.z -= sin(xuanzhuany) * speed;
			changed = 1;
		}
		//上下移动
		XYZ location_land, chunk_land;
		XYZ location_head, chunk_head;
		location_land = get_truelocation({ playerlocation.x - playertall,playerlocation.y,playerlocation.z }, playerchunk);
		chunk_land = get_truechunk({ playerlocation.x - playertall,playerlocation.y,playerlocation.z }, playerchunk);
		location_head = get_truelocation({ playerlocation.x + 1,playerlocation.y,playerlocation.z }, playerchunk);
		chunk_head = get_truechunk({ playerlocation.x + 1,playerlocation.y,playerlocation.z }, playerchunk);
		if (gamemode == 1 && chunks[long(chunk_land.x)][long(chunk_land.y)][long(chunk_land.z)].blocks[long(location_land.x)][long(location_land.y)][long(location_land.z)].can_block_player == 0) {
			camera.x -= 100;
			fall_++;
		}
		else {
			HP -= max(0, fall_ - 2);
			fall_ = 0;
		}
		if (keydown(' ') && (gamemode == 0 || gamemode == 2 || (chunks[long(chunk_land.x)][long(chunk_land.y)][long(chunk_land.z)].blocks[long(location_land.x)][long(location_land.y)][long(location_land.z)].can_block_player&&chunks[long(chunk_head.x)][long(chunk_head.y)][long(chunk_head.z)].blocks[long(location_head.x)][long(location_head.y)][long(location_head.z)].can_block_player == 0))) {
			camera.x += speed;
			changed = 1;
		}
		if (keydown('C')) {
			camera.x -= speed;
			changed = 1;
		}
		//旋转，AI+人工修改
		POINT p;
		if (!keydown('L')) {
			GetCursorPos(&p);
			int dx = p.x - mid.x;
			int dy = p.y - mid.y;

			xuanzhuany += dx * 0.003;
			xuanzhuanx -= dy * 0.003;
			if (xuanzhuanx > 1.5) {
				xuanzhuanx =1.5;
			}
			if (xuanzhuanx < -1.5) {
				xuanzhuanx =-1.5;
			}
			SetCursorPos(mid.y, mid.x);
		}
		
		//		if(keydown('I')){
		//			xuanzhuanx+=0.1;
		//			changed=1;
		//		}
		//		if(keydown('K')){
		//			xuanzhuanx-=0.1;
		//			changed=1;
		//		}
		//		if(keydown('J')){
		//			xuanzhuany-=0.1;
		//			changed=1;
		//		}
		//		if(keydown('L')){
		//			xuanzhuany+=0.1;
		//			changed=1;
		//		}
		//处理旋转
		while (xuanzhuany >= 6.3) {
			xuanzhuany -= 6.3;
		}
		while (xuanzhuany <= -6.3) {
			xuanzhuany += 6.3;
		}
		while (xuanzhuanx >= 6.3) {
			xuanzhuanx -= 6.3;
		}
		while (xuanzhuanx <= -6.3) {
			xuanzhuanx += 6.3;
		}
		//后期处理移动
		XYZ temp = playerchunk;
		player_pianyi.x += camera.x;
		player_pianyi.y += camera.y;
		player_pianyi.z += camera.z;
		camera = { 0,0,0 };
		playerlocation.x += (int)player_pianyi.x / 100;
		playerlocation.y += (int)player_pianyi.y / 100;
		playerlocation.z += (int)player_pianyi.z / 100;
		player_pianyi.x = (int)player_pianyi.x % 100;
		player_pianyi.y = (int)player_pianyi.y % 100;
		player_pianyi.z = (int)player_pianyi.z % 100;
		playerchunk = get_truechunk(playerlocation, playerchunk);
		playerlocation = get_truelocation(playerlocation, playerchunk);
		//		for(int i=0;i<cubecnt;i++){
		//			cubes[i].location.x-=camera.x;
		//			cubes[i].location.y-=camera.y;
		//			cubes[i].location.z-=camera.z;
		//		}
		//		cout<<camera.x<<' '<<camera.y<<' '<<camera.z<<"\n";
		//		cout<<cubecnt<<'\n';
	}
	//	cout<<"测试完毕！\n";
}
int main() {
	cout << "开始执行！请稍等……";

	//按下shift
	push_shift();
	check();//检查
	srand(time(0));
	//创建窗口
	initgraph(stdX, stdY);
	BeginBatchDraw();
	//AI，窗口居中
	HWND hwnd = GetHWnd();

	int screenW = GetSystemMetrics(SM_CXSCREEN);
	int screenH = GetSystemMetrics(SM_CYSCREEN);

	int x = (screenW - stdX) / 2;
	int y = (screenH - stdY) / 2;

	SetWindowPos(
		hwnd,
		NULL,
		x, y,
		0, 0,
		SWP_NOSIZE | SWP_NOZORDER
	);
	while (ShowCursor(FALSE) >= 0);
	//初始化openGL
	//获取easyX窗口信息(hwnd之前用过)
	hdc = GetDC(hwnd);
	//设置窗口标题
	SetWindowText(hwnd, "Survive And Build");
	//设置一个pfd并尝试使用（AI）
	PIXELFORMATDESCRIPTOR pfd = {};
	pfd.nSize = sizeof(PIXELFORMATDESCRIPTOR);
	pfd.nVersion = 1;
	pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
	pfd.iPixelType = PFD_TYPE_RGBA;
	pfd.cColorBits = 32;
	pfd.cDepthBits = 24;
	pfd.cStencilBits = 8;
	//AI生成结束
	format = ChoosePixelFormat(hdc, &pfd);//选择一个最接近pfd的像素类型
	if (format == 0) {//未知错误？
		cout << "错误[error]:format=0\n";
		closegraph();
		return -1;
	}
	bool valid_setpixel=SetPixelFormat(hdc, format, &pfd);//尝试使用format
	if (!valid_setpixel) {//使用失败
		cout << "错误[error]:无法使用format\n";
		closegraph();
		return -1;
	}
	//绑定openGL，AI
	HGLRC hglrc = wglCreateContext(hdc);
	wglMakeCurrent(hdc, hglrc);
	//AI生成结束
	

	glGenTextures(1, &UItexture);
	glBindTexture(GL_TEXTURE_2D, UItexture);

	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	glTexImage2D(
		GL_TEXTURE_2D,
		0,
		GL_RGBA,
		stdX,
		stdY,
		0,
		GL_RGBA,
		GL_UNSIGNED_BYTE,
		nullptr
	);
	//AI，让openGL的坐标和EasyX一致
	glViewport(0, 0, stdX, stdY);

	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrtho(0, stdX, stdY, 0, -1, 1);

	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	//AI生成结束
	//进入游戏

	start();
	while (1) {
	}
	return 0;
}