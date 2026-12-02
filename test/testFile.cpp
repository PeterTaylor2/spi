#include <spi_util/FileUtil.hpp>
#include <spi_util/RuntimeError.hpp>

#include <stdio.h>
#include <iostream>

#include <spi_util/TestRunner.hpp>

static char* g_exe = NULL;

static void testDirname(void)
{
    std::string dn;

    dn = spi_util::path::dirname("hello\\world");
    SPI_UTIL_POST_CONDITION(dn == "hello");

    dn = spi_util::path::dirname("world");
    SPI_UTIL_POST_CONDITION(dn == "");

    dn = spi_util::path::dirname("/world");
    SPI_UTIL_POST_CONDITION(dn == "/");

    dn = spi_util::path::dirname("hello/brave/new/world");
    SPI_UTIL_POST_CONDITION(dn == "hello/brave/new");

}

static void testBasename(void)
{
    std::string bn;

    bn = spi_util::path::basename("hello\\world");
    SPI_UTIL_POST_CONDITION(bn == "world");

    bn = spi_util::path::basename("world");
    SPI_UTIL_POST_CONDITION(bn == "world");

    bn = spi_util::path::basename("/world");
    SPI_UTIL_POST_CONDITION(bn == "world");

    bn = spi_util::path::basename("hello/brave/new/world");
    SPI_UTIL_POST_CONDITION(bn == "world");

}

static void testJoin(void)
{
    std::string bn;

    std::string ffn = spi_util::path::join("hello", "brave", "new", "world", 0);
    SPI_UTIL_POST_CONDITION(ffn == "hello/brave/new/world");

    ffn = spi_util::path::join("", "hello", 0);
    SPI_UTIL_POST_CONDITION(ffn == "hello");
}

static void testNormpath(void)
{
    std::string bn;

    std::string ffn = spi_util::path::normpath("hello/brave/new/world");
    SPI_UTIL_POST_CONDITION(ffn == "hello/brave/new/world");

    ffn = spi_util::path::normpath("./hello/brave/new/world");
    SPI_UTIL_POST_CONDITION(ffn == "hello/brave/new/world");

    ffn = spi_util::path::normpath("../hello/brave/new/./world");
    SPI_UTIL_POST_CONDITION(ffn == "../hello/brave/new/world");

    ffn = spi_util::path::normpath("../hello/brave/new/./world");
    SPI_UTIL_POST_CONDITION(ffn == "../hello/brave/new/world");

    ffn = spi_util::path::normpath("../hello/../brave/new/./world");
    SPI_UTIL_POST_CONDITION(ffn == "../brave/new/world");

    ffn = spi_util::path::normpath("../hello/../hello/brave/new/./world");
    SPI_UTIL_POST_CONDITION(ffn == "../hello/brave/new/world");

    ffn = spi_util::path::normpath("hello/../brave/../hello/brave/new/world");
    SPI_UTIL_POST_CONDITION(ffn == "hello/brave/new/world");

    ffn = spi_util::path::normpath("hello/brave/new/world/../../../world");
    SPI_UTIL_POST_CONDITION(ffn == "hello/world");

}

static void testCwd(void)
{
    std::string cwd = spi_util::path::getcwd();
    std::string exe = spi_util::path::relativePath(g_exe, "");

    std::cout << "cwd: " << cwd << std::endl;
    std::cout << "exe: " << g_exe << std::endl;
    std::cout << "exe: " << exe << std::endl;
}

static void testMkdir(void)
{
    // TODO: these directories will be created in the current directory
    // we should change to the test-results directory first if we can
    std::vector<std::string> toDelete = {
        spi_util::path::convert("temp1/temp2/temp3"),
        spi_util::path::convert("temp1/temp2"),
        spi_util::path::convert("temp1"),
        spi_util::path::convert("temp4")
    };

    // in case a previous run left these directories behind
    for (auto dn : toDelete)
    {
        // do not catch errors here
        // if we can't delete the directory then we would get errors later
        spi_util::RemoveEmptyDirectory(dn);
    }

    std::string temp1 = spi_util::MakeDirectory("temp1");
    std::vector<std::string> temp2_temp3 = spi_util::MakeDirectories("temp1/temp2/temp3");
    std::vector<std::string> temp4 = spi_util::MakeDirectories("temp4");

    for (auto dn : toDelete)
    {
        try
        {
            spi_util::RemoveEmptyDirectory(dn);
        }
        catch (std::exception& e)
        {
            std::cerr << "WARNING in mkdir cleanup: " << e.what() << "\n";
        }
    }

    SPI_UTIL_POST_CONDITION(temp1 == toDelete[2]);
    SPI_UTIL_POST_CONDITION(temp2_temp3.size() == 2);
    SPI_UTIL_POST_CONDITION(temp2_temp3[0] == toDelete[1]);
    SPI_UTIL_POST_CONDITION(temp2_temp3[1] == toDelete[0]);
    SPI_UTIL_POST_CONDITION(temp4[0] == toDelete[3]);
}

int main(int argc, char* argv[])
{
    g_exe = argv[0];
    int errors = spi_util::TestRunner(argc, argv,
                                      "dirname", testDirname,
                                      "basename", testBasename,
                                      "join", testJoin,
                                      "normpath", testNormpath,
                                      "cwd", testCwd,
                                      "mkdir", testMkdir,
                                      nullptr);
    return errors;
}

