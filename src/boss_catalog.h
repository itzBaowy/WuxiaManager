#pragma once
#include <array>
#include <initializer_list>

namespace bhl {
template<typename T, std::size_t Capacity>
struct BossList {
    std::array<T,Capacity> values{};
    std::size_t count{};
    constexpr BossList(std::initializer_list<T> entries):count(entries.size()){
        if(count>Capacity)throw "Boss catalog list too long";
        std::size_t i=0;
        for(auto entry:entries)values[i++]=entry;
    }
    constexpr auto begin() const {return values.data();}
    constexpr auto end() const {return begin()+count;}
    constexpr auto size() const {return count;}
};
enum class BossSignal { Present, Event, Fresh, Timed };
struct BossEntry {
    unsigned type; const wchar_t* name; BossSignal signal;
    BossList<int,50> maps;
    BossList<unsigned,24> weekday, weekend;
    unsigned durationMinutes;
};

// Bách khoa world.json, events.json and public client rules (483416f3863d).
inline constexpr BossEntry bossCatalog[]={
    {940,L"Vạn Niên Ngưu Ma",BossSignal::Event,{21},{},{},0},
    {941,L"Vạn Niên Hỏa Ma",BossSignal::Event,{21},{},{},0},
    {942,L"Vạn Niên Tử Thần",BossSignal::Event,{21},{},{},0},
    {943,L"Viêm Ngục Xích Long",BossSignal::Event,{21},{},{},0},
    {944,L"Lam Tinh Ngưu Ma",BossSignal::Timed,{16},{0,120,240,480,600,720,840,960,1080,1200,1320},{0,120,240,480,600,720,840,960,1080,1200,1320},60},
    {945,L"Địa Hỏa Ma Quân",BossSignal::Timed,{20},{0,120,240,480,600,720,840,960,1080,1200,1320},{0,120,240,480,600,720,840,960,1080,1200,1320},60},
    {946,L"Cửu U Câu Hồn Sứ",BossSignal::Timed,{6},{0,120,240,480,600,720,840,960,1080,1200,1320},{0,120,240,480,600,720,840,960,1080,1200,1320},60},
    {947,L"Long Uyên Hắc Long",BossSignal::Timed,{17},{60,180,420,540,660,780,900,1020,1140,1380},{60,180,420,540,660,780,900,1020,1140,1380},60},
    {949,L"Huyền Tinh Chu Mẫu",BossSignal::Fresh,{9,11,16,17},{},{},0},
    {950,L"Sơn Tiêu Vương",BossSignal::Timed,{2},{60,180,420,540,660,780,900,1020,1140,1380},{60,180,420,540,660,780,900,1020,1140,1380},60},
    {951,L"Bạch Cốt Tướng Quân",BossSignal::Timed,{7,14},{0,120,240,480,600,720,840,960,1080,1200,1320},{0,120,240,480,600,720,840,960,1080,1200,1320},60},
    {952,L"Kim Hoàn Xà Vương",BossSignal::Timed,{2,8},{0,120,240,480,600,720,840,960,1080,1200,1320},{0,120,240,480,600,720,840,960,1080,1200,1320},60},
    {953,L"Hắc Trạch Giao",BossSignal::Timed,{10,13},{0,120,240,480,600,720,840,960,1080,1200,1320},{0,120,240,480,600,720,840,960,1080,1200,1320},60},
    {954,L"Xích Mục Lang Vương",BossSignal::Present,{14},{},{},0},
    {956,L"Sa Tặc Thủ Lĩnh",BossSignal::Timed,{5},{0,120,240,480,600,720,840,960,1080,1200,1320},{0,120,240,480,600,720,840,960,1080,1200,1320},60},
    {957,L"U Minh Quỷ Vương",BossSignal::Timed,{11,20},{0,120,240,480,600,720,840,960,1080,1200,1320},{0,120,240,480,600,720,840,960,1080,1200,1320},60},
    {958,L"Huyết Nguyệt Đọa Tiên",BossSignal::Timed,{32},{0,120,240,480,600,720,840,960,1080,1200,1320},{0,120,240,480,600,720,840,960,1080,1200,1320},60},
    {961,L"Dã Trư Vương",BossSignal::Event,{1},{},{},0},
    {962,L"Cốt Ma Thống Lĩnh",BossSignal::Event,{14},{},{},0},
    {963,L"Liệt Dương Hạt Vương",BossSignal::Event,{2},{},{},0},
    {964,L"Thạch Giáp Thú Vương",BossSignal::Event,{15},{},{},0},
    {965,L"Hoàng Sa Thi Tôn",BossSignal::Event,{5},{},{},0},
    {966,L"Thiên Niên Thụ Vương",BossSignal::Event,{7},{},{},0},
    {967,L"Độc Thiềm Vương",BossSignal::Event,{10},{},{},0},
    {968,L"Tích Dịch Võ Vương",BossSignal::Event,{13},{},{},0},
    {969,L"Oán Kiếm Vương",BossSignal::Event,{8},{},{},0},
    {974,L"Yêu Tướng Phá Thành",BossSignal::Event,{21},{},{},0},
    {979,L"Thanh Tiêu Tinh Long",BossSignal::Fresh,{2,6,9,11,14,15,16},{},{},0},
    {981,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{1},{},{},0},
    {982,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{2},{},{},0},
    {985,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{5},{},{},0},
    {986,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{6},{},{},0},
    {987,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{7},{},{},0},
    {988,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{8},{},{},0},
    {989,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{9},{},{},0},
    {990,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{10},{},{},0},
    {991,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{11},{},{},0},
    {993,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{13},{},{},0},
    {994,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{14},{},{},0},
    {995,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{15},{},{},0},
    {996,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{16},{},{},0},
    {997,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{17},{},{},0},
    {998,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{18},{},{},0},
    {999,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{19},{},{},0},
    {1000,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{20},{},{},0},
    {1005,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{25},{},{},0},
    {1006,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{26},{},{},0},
    {1007,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{27},{},{},0},
    {1009,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{29},{},{},0},
    {1010,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{30},{},{},0},
    {1011,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{31},{},{},0},
    {1012,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{32},{},{},0},
    {1013,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{33},{},{},0},
    {1014,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{34},{},{},0},
    {1021,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{41},{},{},0},
    {1022,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{42},{},{},0},
    {1023,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{43},{},{},0},
    {1024,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{44},{},{},0},
    {1025,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{45},{},{},0},
    {1026,L"Hộ Dược Yêu Vương",BossSignal::Fresh,{46},{},{},0},
    {1040,L"Côn Bằng Tàn Hồn",BossSignal::Timed,{41},{0,120,240,480,600,720,840,960,1080,1200,1320},{0,120,240,480,600,720,840,960,1080,1200,1320},60},
    {1041,L"Thần Tâm Ma Tạng",BossSignal::Timed,{42},{0,120,240,480,600,720,840,960,1080,1200,1320},{0,120,240,480,600,720,840,960,1080,1200,1320},60},
    {1042,L"Bạch Trạch Yêu Hoàng",BossSignal::Timed,{45},{0,120,240,480,600,720,840,960,1080,1200,1320},{0,120,240,480,600,720,840,960,1080,1200,1320},60},
    {1043,L"Hư Không Thôn Thiên Ma",BossSignal::Timed,{43},{0,120,240,480,600,720,840,960,1080,1200,1320},{0,120,240,480,600,720,840,960,1080,1200,1320},60},
    {1044,L"Quy Khư Hải Hoàng",BossSignal::Timed,{44},{0,120,240,480,600,720,840,960,1080,1200,1320},{0,120,240,480,600,720,840,960,1080,1200,1320},60},
    {1045,L"Thiên Huyễn Kính Quân",BossSignal::Timed,{46},{0,120,240,480,600,720,840,960,1080,1200,1320},{0,120,240,480,600,720,840,960,1080,1200,1320},60},
    {1046,L"Huyết Anh Lão Tổ",BossSignal::Timed,{46},{750,1185},{750,1185},60},
    {1056,L"Hư Không Liệt Ma Vương",BossSignal::Event,{43},{},{},0},
    {1057,L"Quy Khư Triều Thú Vương",BossSignal::Event,{44},{},{},0},
    {1058,L"Truyền Thừa Thủ Hộ",BossSignal::Event,{42},{},{},0},
    {1059,L"Tà Tu Thủ Lĩnh",BossSignal::Event,{46},{},{},0},
    {1062,L"Khích Nhãn Yêu",BossSignal::Event,{2,5,6,7,8,9,10,11,13,15,16,17,18,19,20,41,42,43,44,45,46,70,72,73,75,76},{},{},0},
    {1063,L"Bích Diễm Toan Nghê",BossSignal::Present,{80},{},{},0},
    {1075,L"Trúc Đảo Huyền Quy",BossSignal::Fresh,{39},{},{},0},
    {1076,L"Thôn Câu Niêm Vương",BossSignal::Fresh,{39},{},{},0},
    {1088,L"Tử Tiêu Tinh Long",BossSignal::Fresh,{42,44,45},{},{},0},
    {1093,L"Thiên Ma Lão Tổ (phân thân)",BossSignal::Timed,{76},{0,120,240,480,600,720,840,960,1080,1200,1320},{0,120,240,480,600,720,840,960,1080,1200,1320},60},
    {1250,L"Sơn Tiêu Vương · Kim Đan",BossSignal::Fresh,{6,9,11,16,17,20},{},{},0},
    {1251,L"Bạch Cốt Tướng Quân · Kim Đan",BossSignal::Fresh,{6,9,16,17},{},{},0},
    {1252,L"Kim Hoàn Xà Vương · Kim Đan",BossSignal::Fresh,{6,9,11,16,17,20},{},{},0},
    {1253,L"Hắc Trạch Giao · Kim Đan",BossSignal::Fresh,{9,11,16,20},{},{},0},
    {1263,L"Liệt Dương Hạt Vương · Kim Đan",BossSignal::Fresh,{9,11,16,20},{},{},0},
    {1264,L"Thạch Giáp Thú Vương · Kim Đan",BossSignal::Fresh,{9,11,16,20},{},{},0},
    {1265,L"Hoàng Sa Thi Tôn · Kim Đan",BossSignal::Fresh,{9,11,16,20},{},{},0},
    {1266,L"Thiên Niên Thụ Vương · Kim Đan",BossSignal::Fresh,{9,11,16,20},{},{},0},
    {1268,L"Tích Dịch Võ Vương · Kim Đan",BossSignal::Fresh,{9,11,16,20},{},{},0},
    {1269,L"Oán Kiếm Vương · Kim Đan",BossSignal::Fresh,{9,11,16,20},{},{},0},
    {1290,L"Đào Hoa Yêu Cơ",BossSignal::Timed,{26},{800,1160},{800,1160},60},
    {1291,L"Lôi Hỏa Kỳ Lân",BossSignal::Timed,{17},{800,1160},{800,1160},60},
    {1292,L"Phong Diệp Ma Quân",BossSignal::Timed,{27},{800,1160},{800,1160},60},
    {1293,L"Băng Phách Tuyết Viên",BossSignal::Timed,{29},{800,1160},{800,1160},60},
};
struct BossMapEntry {int id; const wchar_t* name;};
inline constexpr BossMapEntry bossMaps[]={
    {1,L"Kinh Cức Lâm"},
    {2,L"Liệt Dương Sa Mạc"},
    {5,L"Kim Sa Hạp Cốc"},
    {6,L"Cửu U Chiểu"},
    {7,L"Thiên Niên Cổ Lâm"},
    {8,L"Vân Tiêu Phế Tông"},
    {9,L"Ngọc Liên Trạch"},
    {10,L"Lục Chướng Trạch"},
    {11,L"U Minh Trạch"},
    {13,L"Hắc Vụ Trạch"},
    {14,L"Vong Hồn Cổ Thành"},
    {15,L"Thạch Xà Lĩnh"},
    {16,L"Lam Tinh Hạp"},
    {17,L"Long Uyên Phong"},
    {18,L"Âm Thủy Động"},
    {19,L"Vạn Khuẩn Linh Quật"},
    {20,L"Địa Hỏa Ma Uyên"},
    {21,L"Thanh Vân Thành"},
    {25,L"Lạc Hà Khẩu"},
    {26,L"Tử Trúc Lâm"},
    {27,L"Phong Hồng Đạo"},
    {29,L"Hàn Băng Nguyên"},
    {30,L"Vân Hải Thạch Lâm"},
    {31,L"Tinh Vẫn Khư"},
    {32,L"Huyết Nguyệt Cốc"},
    {33,L"Cổ Thần Chiến Trường"},
    {34,L"Băng Phách Động"},
    {39,L"Vọng Nguyệt Trúc Hồ"},
    {41,L"Phù Không Quần Đảo"},
    {42,L"Thần Hài Cốt Nguyên"},
    {43,L"Hư Không Liệt Cốc"},
    {44,L"Quy Khư Hải Nhãn"},
    {45,L"Vạn Yêu Linh Sơn"},
    {46,L"Thái Hư Tinh Hà"},
    {70,L"Huyết Vụ Quan"},
    {72,L"Thực Cốt Lâm"},
    {73,L"Vạn Hồn Uyên"},
    {75,L"Huyết Trì Ma Lĩnh"},
    {76,L"Thiên Ma Cổ Điện"},
    {80,L"Bích Diễm Uyên"},
};

constexpr const BossEntry* FindBoss(int map,unsigned type){
    for(const auto& boss:bossCatalog)if(boss.type==type){
        for(int id:boss.maps)if(id==map)return &boss;
        break;
    }
    return nullptr;
}
}
