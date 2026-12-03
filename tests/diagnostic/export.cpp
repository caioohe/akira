#include "log/diagnostic_export.hpp"
#include <cassert>
#include <sstream>
int main(){
 namespace fs=std::filesystem;using namespace akira::log::diagnostic;
 auto dir=fs::temp_directory_path()/"akira-export-test";fs::remove_all(dir);fs::create_directories(dir/"logs");
 {std::ofstream log(dir/"logs"/"1.log");log<<"secret-token=password\nHOME: physical edge pressed=1\nHOME: mapped pressed=1 PS=1 mapped-pad=1\nHOME: physical edge pressed=1 secret=password\n";}
 for(int i=0;i<130;++i)sample("fps="+std::to_string(i));
 assert(exportReport(dir/"logs",dir/"out"/"diagnostic.txt","test-build"));
 std::ifstream in(dir/"out"/"diagnostic.txt");std::stringstream text;text<<in.rdbuf();auto s=text.str();
 assert(s.find("test-build")!=s.npos);assert(s.find("fps=129")!=s.npos);assert(s.find("fps=0\n")==s.npos);
 assert(s.find("secret")==s.npos);assert(s.find("password")==s.npos);assert(s.find("PS=1")!=s.npos);
 assert(exportReport(dir/"missing",dir/"out"/"diagnostic.txt","new-build"));fs::remove_all(dir);
}
