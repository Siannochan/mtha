#include <iostream>
#include <fstream>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <cstring>
#include <chrono>
#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <cmath>
#include <random>
#include <ctime>
#include <numa.h>
#include <omp.h>
#include <unistd.h>

#define NULLPO nullptr

using namespace std;

const unsigned int BLOCK_SIZE = 1000;

unordered_map<string, unsigned> tagkv2offset;
unordered_map<string, pair<unsigned, unsigned>> metricRange;
unsigned queryCount, postingsLineCount, serieskeyCount;

struct QueryInfo {
    string queryMetric;
    vector<string> queryTagkv;
};
vector<QueryInfo> queryInfo;
vector<unsigned> postingsLength, serieskeyLength;

unsigned **postingsLocal, **postingsRemote;
char **serieskeyLocal, **serieskeyRemote;
double **dataPoint;

chrono::microseconds forwardIndexDuration;
chrono::microseconds invertedIndexDuration;
chrono::microseconds IODuration;
chrono::microseconds filterDuration;

void recallProcessLocal(unsigned queryId)
{
    // <posting number, flag> flag: 1 for alive, 0 for unknown, -1 for dead.
    vector<pair<unsigned, int>> originalPostings;
    // cout << queryId << endl;
    auto metricRes = metricRange.find(queryInfo[queryId].queryMetric);
    if(metricRes == metricRange.end()) return; // { cout << queryInfo[queryId].queryMetric << endl; return; }
    unsigned l, r;
    l = metricRes->second.first;
    r = metricRes->second.second;
    for(int i = 0; i < queryInfo[queryId].queryTagkv.size(); ++i)
    {
        auto start = chrono::system_clock::now(); //forward index duration start.
        auto res = tagkv2offset.find(queryInfo[queryId].queryTagkv[i]);
        if(res == tagkv2offset.end()) return; // { cout << queryInfo[queryId].queryTagkv[i] << endl; return; }
        auto end = chrono::system_clock::now(); // forward index duration end.
        forwardIndexDuration += chrono::duration_cast<chrono::microseconds>(end - start);

        start = chrono::system_clock::now(); // invert index duration start.
        for(auto &k : originalPostings) if(k.second == 1) k.second = 0;
        unsigned pos = 0, postingId = res->second;
        for(int j = 0; j < postingsLength[postingId]; ++j)
        {
            if(i == 0 && l <= postingsLocal[postingId][j] && postingsLocal[postingId][j] <= r)
                originalPostings.emplace_back(make_pair(postingsLocal[postingId][j], 1));
            else if(i)
            {
                if(pos >= originalPostings.size()) continue;
                while(pos < originalPostings.size() - 1 && originalPostings[pos].first < postingsLocal[postingId][j])
                {originalPostings[pos++].second = -1;} // お前はもう死んでいる。
                if(pos < originalPostings.size() - 1 &&
                originalPostings[pos].first == postingsLocal[postingId][j] && originalPostings[pos].second == 0)
                    originalPostings[pos++].second = 1;
                if(postingsLength[postingId] == 0)
                    while(pos < originalPostings.size()) originalPostings[pos++].second = -1;
            }
        }
        end = chrono::system_clock::now(); // invert index duration end.
        invertedIndexDuration += chrono::duration_cast<chrono::microseconds>(end - start);
    }
    auto start = chrono::system_clock::now(); // invert index duration start.
    vector<unsigned> postingIntersection;
    for(auto &k : originalPostings)
        if(k.second == 1) postingIntersection.emplace_back(k.first);


    auto end = chrono::system_clock::now(); // invert index duration end.
    invertedIndexDuration += chrono::duration_cast<chrono::microseconds>(end - start);

    start = chrono::system_clock::now(); // invert index duration start.
    ofstream outfile("QueryResult/query_result_" + to_string(queryId));
    long double avg = 0;
    for(auto &i : postingIntersection)
    {
        random_device rd;
        ranlux24 gen(rd());
        uniform_int_distribution<unsigned> rnd(0, 10000);
        outfile << serieskeyLocal[i] << endl;
        unsigned dataPointId = rnd(rd);
        long double sum[8];
        memset(sum, 0, sizeof(sum));
#pragma omp parallel for
        for(int j = 0; j < 16; ++j)
        {
            for(int k = 0; k < 10000; ++k) sum[j] += dataPoint[(dataPointId + j) % 1000][k];
            sum[j] /= 10000;
        }
        for(auto &i : sum) avg += i;
    }

    if(!postingIntersection.empty())
    {
        avg /= 8 * postingIntersection.size();
        outfile << avg << endl;
    }
    outfile.close();
    end = chrono::system_clock::now(); // invert index duration end.
    IODuration += chrono::duration_cast<chrono::microseconds>(end - start);
}

void recallProcessRemote(unsigned queryId)
{
    // <posting number, flag> flag: 1 for alive, 0 for unknown, -1 for dead.
    vector<pair<unsigned, int>> originalPostings;

    auto metricRes = metricRange.find(queryInfo[queryId].queryMetric);
    if(metricRes == metricRange.end()) return;
    unsigned l, r;
    l = metricRes->second.first;
    r = metricRes->second.second;
    for(int i = 0; i < queryInfo[queryId].queryTagkv.size(); ++i)
    {
        auto start = chrono::system_clock::now(); //forward index duration start.
        auto res = tagkv2offset.find(queryInfo[queryId].queryTagkv[i]);
        if(res == tagkv2offset.end()) return;
        auto end = chrono::system_clock::now(); // forward index duration end.
        forwardIndexDuration += chrono::duration_cast<chrono::microseconds>(end - start);

        start = chrono::system_clock::now(); // invert index duration start.
        for(auto &k : originalPostings) if(k.second == 1) k.second = 0;
        unsigned pos = 0, postingId = res->second;
        for(int j = 0; j < postingsLength[postingId]; ++j)
        {
            if(i == 0 && l <= postingsRemote[postingId][j] && postingsRemote[postingId][j] <= r)
                originalPostings.emplace_back(make_pair(postingsRemote[postingId][j], 1));
            else if(i)
            {
                if(pos >= originalPostings.size()) continue;
                while(pos < originalPostings.size() - 1 && originalPostings[pos].first < postingsRemote[postingId][j])
                {originalPostings[pos++].second = -1;} // お前はもう死んでいる。
                if(pos < originalPostings.size() - 1 &&
                   originalPostings[pos].first == postingsRemote[postingId][j] && originalPostings[pos].second == 0)
                    originalPostings[pos++].second = 1;
                if(postingsLength[postingId] == 0)
                    while(pos < originalPostings.size()) originalPostings[pos++].second = -1;
            }
        }
        end = chrono::system_clock::now(); // invert index duration end.
        invertedIndexDuration += chrono::duration_cast<chrono::microseconds>(end - start);
    }

    auto start = chrono::system_clock::now(); // invert index duration start.
    vector<unsigned> postingIntersection;
    for(auto &k : originalPostings)
        if(k.second == 1) postingIntersection.emplace_back(k.first);


    auto end = chrono::system_clock::now(); // invert index duration end.
    invertedIndexDuration += chrono::duration_cast<chrono::microseconds>(end - start);

    ofstream outfile("QueryResult/query_result_" + to_string(queryCount));
    for(auto &i : postingIntersection)
        outfile << serieskeyRemote[i] << endl;
    outfile.close();
}

void readInfo()
{
    ifstream infile("tagkvMp");
    char tagkv[10005];
    unsigned long long offset, postingCount = 0;
    while(infile.getline(tagkv, 10000))
    {
        infile >> offset;
        tagkv2offset.insert(make_pair(tagkv, postingCount++));
        infile.getline(tagkv, 10000);
    }
    infile.close();

    infile.open("metricInfo");
    string metric;
    unsigned l, r;
    while(infile >> metric)
    {
        infile >> l >> r;
        metricRange.insert(make_pair(metric, make_pair(l, r)));
    }
    infile.close();
}

void readQuery(const string& filename)
{
    unsigned tagsCount;
    ifstream infile(filename);
    string tagk, tagv;
    QueryInfo queryInfo1;
    while(infile >> queryInfo1.queryMetric)
    {
        infile >> tagsCount;
        queryInfo1.queryTagkv.clear();
        while(tagsCount--)
        {
            infile >> tagk >> tagv;
            queryInfo1.queryTagkv.emplace_back(tagk + "\u001F" + tagv);
        }
        queryInfo.emplace_back(queryInfo1);
        ++queryCount;
    }
    infile.close();
}

void parallelRecall(unsigned threadNum, unsigned remoteAccessRate)
{
    omp_set_num_threads(threadNum);
    // bind threads to specified cpu node
//#pragma omp parallel for
//    for (int i = 0; i < threadNum; i++)
//    {
//        int socket_id = i / 96;
//        assert(numa_run_on_node(socket_id) == 0);
//    }

    random_device rd;
    ranlux24 gen(rd());
    uniform_int_distribution<unsigned> rnd(1, 100);

#pragma omp parallel for
    for (int i = 0; i < threadNum; ++i)
    {
        for(int j = 0; j < ceil((double)queryCount / threadNum); ++j)
        {
            if(i * threadNum + j >= queryCount) break;
            if(rnd(rd) > remoteAccessRate)
                recallProcessLocal(i * threadNum + j);
            else
                recallProcessRemote(i * threadNum + j);
        }
    }
}

void dataLoad(unsigned localNodeId, unsigned remoteNodeId)
{
    // postings load.
    ifstream postingFile("originPosting",ios::in|ios::binary);
    postingFile.read((char *)&postingsLineCount, sizeof(unsigned));
    // allocate memory on specified memory node.
    postingsLocal = (unsigned**)numa_alloc_onnode(sizeof(unsigned*) * postingsLineCount, localNodeId);
    postingsRemote = (unsigned**)numa_alloc_onnode(sizeof(unsigned*) * postingsLineCount, remoteNodeId);

    unsigned siz;
    for (int i = 0; i < postingsLineCount; ++i)
    {
        postingFile.read((char *)&siz, sizeof(unsigned));
        postingsLength.emplace_back(siz);
        postingsLocal[i] = (unsigned*)numa_alloc_onnode(sizeof(unsigned) * siz, localNodeId);
        postingsRemote[i] = (unsigned*)numa_alloc_onnode(sizeof(unsigned) * siz, remoteNodeId);
        for(int j = 0; j < siz; ++j)
        {
            postingFile.read((char *)&postingsLocal[i][j], sizeof(unsigned));
            postingsRemote[i][j] = postingsLocal[i][j];
        }
    }
    postingFile.close();

    // serieskeys load.
    ifstream serieskeysFile("../data/series_key_709");
    string line;
    unsigned long long sizeCount = 0;
    while(getline(serieskeysFile,line)) ++serieskeyCount, serieskeyLength.emplace_back(line.length() + 1), sizeCount += line.length();
    serieskeysFile.close();

    serieskeyLocal = (char**)numa_alloc_onnode(sizeof(char*) * serieskeyCount, localNodeId);
    serieskeyRemote = (char**)numa_alloc_onnode(sizeof(char*) * serieskeyCount, remoteNodeId);
    serieskeysFile.open("../data/series_key_709");
    unsigned long long sLSum
    for (int i = 0; i < serieskeyCount; ++i)
    {
        //if(i % 10000 == 0) cout << i << endl;
        serieskeyLocal[i] = (char*)numa_alloc_onnode(sizeof(char) * serieskeyLength[i], localNodeId);
        //serieskeyRemote[i] = (char*)numa_alloc_onnode(sizeof(char) * serieskeyLength[i], remoteNodeId);
        serieskeysFile.getline(serieskeyLocal[i], serieskeyLength[i]);
        for(int j = 0; j < serieskeyLength[i]; ++j)
        {
            //serieskeyLocal[i][j] = serieskeysFile.get();
            //serieskeyRemote[i][j] = serieskeyLocal[i][j];
        }
        //if(i > 168000 && i < 169000) cout << i << endl;

        //if(i == 168000) cout << serieskeyRemote[i] << endl;
        //if(i == 520000) sleep(30000);
    }
    serieskeysFile.close();

    // data point create.
    dataPoint = (double**)numa_alloc_onnode(sizeof(double*) * 1000, localNodeId);

    random_device rd;
    ranlux24 gen(rd());
    uniform_real_distribution<double> rnd(-1e9, 1e9);

    for(int i = 0; i < 1000; ++i)
        dataPoint[i] = (double*)numa_alloc_onnode(sizeof(double) * 10000, localNodeId);

    for(int i = 0; i < 1000; ++i)
        for(int j = 0; j < 10000; ++j)
            dataPoint[i][j] = rnd(rd);
}
void destroy()
{
    // free memory
    for(int i = 0; i < postingsLineCount; i++)
    {
        numa_free(postingsLocal[i], sizeof(unsigned) * postingsLength[i]);
        numa_free(postingsRemote[i], sizeof(unsigned) * postingsLength[i]);
    }
    numa_free(postingsLocal, sizeof(unsigned*) * postingsLineCount);
    numa_free(postingsRemote, sizeof(unsigned*) * postingsLineCount);

    for(int i = 0; i < serieskeyCount; i++)
    {
        numa_free(serieskeyLocal[i], sizeof(unsigned) * serieskeyLength[i]);
        //numa_free(serieskeyRemote[i], sizeof(unsigned) * serieskeyLength[i]);
    }
    numa_free(serieskeyLocal, sizeof(unsigned*) * serieskeyCount);
    //numa_free(serieskeyRemote, sizeof(unsigned*) * serieskeyCount);
}

int main(int argc, char* argv[])
{
    readInfo();
    dataLoad(atoi(argv[1]), atoi(argv[2]));
    cout << "QAQ" << endl;
    readQuery("Queries"); // Edit this to address query file.
    cout << "QAQ" << endl;

    for(int i = 63; i < 64; i == 1 ? ++i : i += 2)
    {
        auto start = chrono::system_clock::now();
        parallelRecall(32, 0);
        auto end = chrono::system_clock::now();
        auto realTime = chrono::duration_cast<chrono::microseconds>(end - start);
        cout << "Real time cost of " << i << " thread(s): " << ((double)((realTime).count()) *
                                       chrono::microseconds::period::num) << endl;
    }
    destroy();

    auto allDuration = forwardIndexDuration + invertedIndexDuration + IODuration + filterDuration;
    cout << "Forward index time cost: " << ((double)(forwardIndexDuration.count()) *
                              chrono::microseconds::period::num) << endl;
    cout << "Inverted index time cost: " << ((double)(invertedIndexDuration.count()) *
                              chrono::microseconds::period::num) << endl;
    cout << "IO time cost: " << ((double)(IODuration.count()) *
                              chrono::microseconds::period::num) << endl;
    cout << "Filter time cost: " << ((double)(filterDuration.count()) *
                              chrono::microseconds::period::num) << endl;
    cout << "Total time cost: " << ((double)((allDuration).count()) *
                              chrono::microseconds::period::num) << endl;
    return 0;
}
