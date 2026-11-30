#pragma once
#include <vector>
namespace intel {
struct Language {
  const char *id;
  const char *extensions;
  const char *words;
};
inline const std::vector<Language> &languages() {
  static const std::vector<Language> data = {
      {"text", ".txt", ""},
      {"c", ".c",
       "auto break case char const continue default do double else enum extern "
       "float for goto if inline int long register restrict return short "
       "signed sizeof static struct switch typedef union unsigned void "
       "volatile while _Bool _Atomic _Thread_local _Alignas _Alignof _Complex "
       "_Generic _Imaginary _Noreturn _Static_assert alignas alignof bool "
       "false true nullptr static_assert thread_local typeof typeof_unqual "
       "constexpr _BitInt"},
      {"cpp", ".cpp .cc .cxx .h .hpp .hh .hxx .ipp .inl .tpp .c++ .h++",
       "alignas alignof asm auto bool break case catch char char8_t char16_t "
       "char32_t class concept const consteval constexpr constinit const_cast "
       "continue co_await co_return co_yield decltype default delete do double "
       "dynamic_cast else enum explicit export extern false float for friend "
       "goto if inline int long mutable namespace new noexcept nullptr "
       "operator private protected public register reinterpret_cast requires "
       "return short signed sizeof static static_assert static_cast struct "
       "switch template this thread_local throw true try typedef typeid "
       "typename union unsigned using virtual void volatile wchar_t while and "
       "and_eq bitand bitor compl not not_eq or or_eq xor xor_eq"},
      {"java", ".java",
       "abstract assert boolean break byte case catch char class const "
       "continue default do double else enum exports extends final finally "
       "float for goto if implements import instanceof int interface long "
       "module native new non-sealed null open package permits private "
       "protected public record requires return sealed short static strictfp "
       "super switch synchronized this throw throws transient true false try "
       "var void volatile while yield"},
      {"kotlin", ".kt .kts",
       "as break class continue do else false for fun if in interface is null "
       "object package return super this throw true try typealias typeof val "
       "var when while by catch constructor delegate dynamic field file "
       "finally get import init param property receiver set setparam where "
       "actual abstract annotation companion const crossinline data enum "
       "expect external final infix inline inner internal lateinit noinline "
       "open operator out override private protected public reified sealed "
       "suspend tailrec vararg"},
      {"csharp", ".cs",
       "abstract as async await base bool break byte case catch char checked "
       "class const continue decimal default delegate do double else enum "
       "event explicit extern false finally fixed float for foreach goto if "
       "implicit in int interface internal is lock long namespace new null "
       "object operator out override params private protected public readonly "
       "record ref return sbyte sealed short sizeof stackalloc static string "
       "struct switch this throw true try typeof uint ulong unchecked unsafe "
       "ushort using var virtual void volatile while yield"},
      {"javascript", ".js .jsx .mjs .cjs",
       "async await break case catch class const continue debugger default "
       "delete do else export extends false finally for function if import in "
       "instanceof let new null return super switch this throw true try typeof "
       "undefined var void while with yield"},
      {"typescript", ".ts .tsx .mts .cts",
       "abstract any as async await boolean break case catch class const "
       "constructor continue declare default delete do else enum export "
       "extends false finally for function if implements import in infer "
       "instanceof interface is keyof let namespace never new null number "
       "object private protected public readonly return string super switch "
       "symbol this throw true try type typeof undefined unknown var void "
       "while yield"},
      {"go", ".go",
       "break case chan const continue default defer else fallthrough for func "
       "go goto if import interface map package range return select struct "
       "switch type var bool byte int string true false nil"},
      {"python", ".py .pyw .pyi",
       "and as assert async await break class continue def del elif else "
       "except False finally for from global if import in is lambda None "
       "nonlocal not or pass raise return True try while with yield match "
       "case"},
      {"json", ".json .jsonc .code-workspace", "true false null"},
      {"shell", ".sh .bash .zsh",
       "if then else elif fi for while until do done case esac in function "
       "select time coproc return exit break continue export local readonly "
       "declare set unset source echo printf test true false"},
      {"sql", ".sql",
       "select from where join inner left right outer on as and or not null "
       "true false insert into values update set delete create table alter "
       "drop index primary key foreign references distinct group by order "
       "having limit offset union all case when then else end begin commit "
       "rollback grant revoke exists between like in is asc desc with "
       "returning"},
      {"xml", ".xml .xsd .svg .xsl .ui", ""},
      {"html", ".html .htm .xhtml", ""},
      {"css", ".css .scss .less", ""},
      {"yaml", ".yaml .yml", "true false null yes no on off"},
      {"cmake", ".cmake",
       "cmake_minimum_required project set option add_executable add_library "
       "target_link_libraries target_include_directories find_package include "
       "if else elseif endif foreach endforeach function endfunction install "
       "message return add_subdirectory enable_testing add_test "
       "add_compile_definitions add_compile_options add_custom_command "
       "add_custom_target add_definitions add_dependencies add_link_options "
       "aux_source_directory block break build_command cmake_file_api "
       "cmake_host_system_information cmake_language cmake_path cmake_policy "
       "configure_file continue create_test_sourcelist define_property else "
       "endblock endmacro endwhile execute_process export file find_file "
       "find_library find_path find_program get_cmake_property "
       "get_directory_property get_filename_component get_property "
       "get_source_file_property get_target_property get_test_property "
       "include_directories include_external_msproject include_guard "
       "include_regular_expression link_directories link_libraries list "
       "load_cache macro mark_as_advanced math option project "
       "remove_definitions separate_arguments set_directory_properties "
       "set_property set_source_files_properties set_target_properties "
       "set_tests_properties site_name source_group string "
       "target_compile_definitions target_compile_features "
       "target_compile_options target_link_directories target_link_options "
       "target_precompile_headers target_sources try_compile try_run unset "
       "variable_watch while"},
      {"make", ".mk .mak", ""},
      {"lua", ".lua",
       "and break do else elseif end false for function goto if in local nil "
       "not or repeat return then true until while"},
      {"rust", ".rs",
       "as async await break const continue crate dyn else enum extern false "
       "fn for if impl in let loop match mod move mut pub ref return self Self "
       "static struct super trait true type unsafe use where while"},
      {"ruby", ".rb .rake .gemspec",
       "BEGIN END alias and begin break case class def defined do else elsif "
       "end ensure false for if in module next nil not or redo rescue retry "
       "return self super then true undef unless until when while yield"},
      {"perl", ".pl .pm .t",
       "if elsif else unless while until for foreach continue last next redo "
       "goto return sub my our local state package use require no given when "
       "default die eval print say shift undef defined do and or not xor eq ne "
       "lt gt le ge cmp"},
      {"php", ".php .phtml .php8",
       "abstract and array as break callable case catch class clone const "
       "continue declare default die do echo else elseif empty enddeclare "
       "endfor endforeach endif endswitch endwhile enum eval exit extends "
       "final finally fn for foreach function global goto if implements "
       "include include_once instanceof insteadof interface isset list match "
       "namespace new or print private protected public readonly require "
       "require_once return static switch throw trait try unset use var while "
       "xor yield true false null"},
      {"powershell", ".ps1 .psm1 .psd1",
       "begin break catch class continue data define do dynamicparam else "
       "elseif end enum exit filter finally for foreach from function if in "
       "param process return switch throw trap try until using var while "
       "workflow parallel sequence"},
      {"ini", ".ini .cfg .properties .desktop .gitconfig", ""},
      {"batch", ".bat .cmd",
       "assoc break call cd chcp chdir cls color copy date del dir echo "
       "endlocal erase exit for ftype goto if md mkdir move path pause popd "
       "prompt pushd rd rem ren rename rmdir set setlocal shift start time "
       "title type ver verify vol"},
      {"diff", ".diff .patch", ""},
      {"markdown", ".md .markdown", ""},
  };
  return data;
}
} // namespace intel
