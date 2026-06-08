#include <fstream>
#include <random>
#include <ctime>
#include <cstring>
#include <iostream>

using namespace std;

int main()
{
    string query[10000];
    ifstream infile("generatedQueries");
    int i = 0;
    while(getline(infile, query[i])) ++i;
    infile.close();

    random_device rd;
    ranlux24 gen(rd());
    uniform_int_distribution<unsigned> rnd(0, i);

    string randomizedQuery[i];
    bool vis[i];
    memset(vis, 0, sizeof(vis));
    for(int j = 0; j < i; ++j)
    {
        for(int k = rnd(rd);; ++k)
        {
            if(!vis[k % i])
            {
                vis[k % i] = true;
                cout << k % i << endl;
                randomizedQuery[k % i] = query[j];
                cout << query[j] << endl;
                cout << randomizedQuery[k % i] << endl;
                break;
            }
        }
    }

    ofstream outfile("randomizedQueries");
    for(int j = 0; j < i; ++j)
        outfile << randomizedQuery[j] << endl;
    outfile.close();
}